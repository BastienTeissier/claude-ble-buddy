"""Bridge entry point: `python -m claude_buddy_bridge` or
`claude-buddy-bridge`. `--mock-ble` swaps the writer for an in-memory queue
so the Bridge can run without a flashed Buddy (useful for hook development).
"""

from __future__ import annotations

import argparse
import asyncio
import logging
import os

from aiohttp import web

from .app import build_app
from .bleak_writer import BleakStatusWriter
from .mock_writer import MockStatusWriter
from .state import BridgeState
from .status_writer import StatusWriter


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    p = argparse.ArgumentParser(prog="claude-buddy-bridge")
    p.add_argument("--mock-ble", action="store_true", default=os.environ.get("MOCK_BLE") == "1")
    p.add_argument("--port", type=int, default=int(os.environ.get("BRIDGE_PORT", "8765")))
    p.add_argument("--device-name", default=os.environ.get("BUDDY_DEVICE_NAME", "ClaudeBuddy"))
    return p.parse_args(argv)


async def _serve(args: argparse.Namespace) -> None:
    writer: StatusWriter
    if args.mock_ble:
        writer = MockStatusWriter()
        logging.info("Bridge starting with MockStatusWriter (--mock-ble)")
    else:
        bleak = BleakStatusWriter(device_name=args.device_name)
        await bleak.connect()
        writer = bleak

    state = BridgeState(writer=writer)
    app = build_app(state)
    runner = web.AppRunner(app)
    await runner.setup()
    site = web.TCPSite(runner, "127.0.0.1", args.port)
    await site.start()
    logging.info("Bridge listening on http://127.0.0.1:%d", args.port)
    try:
        while True:
            await asyncio.sleep(3600)
    finally:
        await runner.cleanup()
        await writer.aclose()


def main(argv: list[str] | None = None) -> None:
    logging.basicConfig(
        level=logging.INFO,
        format="%(asctime)s %(levelname)s %(name)s: %(message)s",
    )
    args = parse_args(argv)
    asyncio.run(_serve(args))


if __name__ == "__main__":
    main()
