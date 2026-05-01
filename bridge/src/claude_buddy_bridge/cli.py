"""Bridge entry point: `python -m claude_buddy_bridge` or
`claude-buddy-bridge`. `--mock-ble` swaps the writer for an in-memory queue
so the Bridge can run without a flashed Buddy (useful for hook development).
"""

from __future__ import annotations

import argparse
import asyncio
import contextlib
import logging
import os

from aiohttp import web

from .app import build_app
from .bleak_writer import BleakStatusWriter
from .mock_writer import MockStatusWriter
from .state import STATE_IDLE, BridgeState
from .status_writer import StatusWriter

# Mirrors firmware/src/ble.h EVENT_TAP_SINGLE.
EVENT_TAP_SINGLE = 0x01

log = logging.getLogger(__name__)


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    p = argparse.ArgumentParser(prog="claude-buddy-bridge")
    p.add_argument("--mock-ble", action="store_true", default=os.environ.get("MOCK_BLE") == "1")
    p.add_argument("--port", type=int, default=int(os.environ.get("BRIDGE_PORT", "8765")))
    p.add_argument("--device-name", default=os.environ.get("BUDDY_DEVICE_NAME", "ClaudeBuddy"))
    return p.parse_args(argv)


async def _serve(args: argparse.Namespace) -> None:
    writer: StatusWriter
    supervisor: asyncio.Task[None] | None = None

    if args.mock_ble:
        writer = MockStatusWriter()
        log.info("Bridge starting with MockStatusWriter (--mock-ble)")
        state = BridgeState(writer=writer)
    else:
        bleak = BleakStatusWriter(device_name=args.device_name)
        state = BridgeState(writer=bleak)

        async def on_connect() -> None:
            # ADR-0001 / Q8: write IDLE on every (re)connect so a stale
            # last-known state from before a disconnect doesn't linger.
            try:
                await state.push(STATE_IDLE, msg="", session_id=None)
            except Exception as exc:
                log.warning("on_connect IDLE push failed: %r", exc)

        async def on_event(data: bytes) -> None:
            if not data:
                return
            event = data[0]
            log.info("[tap] event=0x%02X", event)
            if event != EVENT_TAP_SINGLE:
                return
            # v1 is session-agnostic (ADR-0002); pass None and let
            # clear_alert fall back across sessions if needed.
            try:
                await state.clear_alert(session_id=None)
            except Exception as exc:
                log.warning("clear_alert after tap failed: %r", exc)

        bleak.set_event_callback(on_event)
        bleak.set_connect_callback(on_connect)
        writer = bleak
        supervisor = asyncio.create_task(bleak.run_forever(), name="ble-supervisor")
        log.info("Bridge starting; BLE supervisor seeking '%s'", args.device_name)

    app = build_app(state)
    runner = web.AppRunner(app)
    await runner.setup()
    site = web.TCPSite(runner, "127.0.0.1", args.port)
    await site.start()
    log.info("Bridge listening on http://127.0.0.1:%d", args.port)

    try:
        while True:
            await asyncio.sleep(3600)
    finally:
        await runner.cleanup()
        await writer.aclose()
        if supervisor is not None:
            supervisor.cancel()
            with contextlib.suppress(asyncio.CancelledError, Exception):
                await supervisor


def main(argv: list[str] | None = None) -> None:
    logging.basicConfig(
        level=logging.INFO,
        format="%(asctime)s %(levelname)s %(name)s: %(message)s",
    )
    args = parse_args(argv)
    asyncio.run(_serve(args))


if __name__ == "__main__":
    main()
