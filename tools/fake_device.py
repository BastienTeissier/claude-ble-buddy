#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["aiohttp>=3.9"]
# ///
"""Fake Buddy device — accepts the same HTTP API as the Bridge and prints
state changes with ASCII-art frames so hooks can be developed without an
ESP32. Run with `make fake-device` or directly: `uv run --script
tools/fake_device.py`.

Listens on FAKE_DEVICE_PORT (default 9999), separate from the real Bridge so
both can run side-by-side.
"""

from __future__ import annotations

import os
import sys

from aiohttp import web

# Mirrors the activity-layer state codes in firmware/src/ble.h.
STATE_NAMES: dict[int, str] = {
    0x00: "IDLE",
    0x01: "THINKING",
    0x02: "WORKING_BASH",
    0x03: "WORKING_EDIT",
    0x04: "WAITING",
    0x05: "HAPPY",
    0x06: "WORRIED",
    0x07: "ALERT",
}

# Each frame is six lines high to match the spec's "buddy" silhouette.
FRAMES: dict[int, str] = {
    0x00: r"""
        +----------+
        |  -    -  |
        |    .     |
        |   ___    |
        +----------+""",
    0x01: r"""
        +----------+
        |  o    o  |   ?
        |    .     |
        |   ---    |
        +----------+""",
    0x02: r"""
        +----------+
        |  o    o  |   $_
        |    o     |
        |   ===    |
        +----------+""",
    0x03: r"""
        +----------+
        |  o    o  |   /\
        |    o     |
        |   ===    |
        +----------+""",
    0x04: r"""
        +----------+
        |  -    -  |   ...
        |    .     |
        |   ---    |
        +----------+""",
    0x05: r"""
        +----------+
        |  ^    ^  |   :)
        |    .     |
        |   \_/    |
        +----------+""",
    0x06: r"""
        +----------+
        |  o    o  |   :(
        |    .     |
        |   /-\    |
        +----------+""",
    0x07: r"""
        +----------+
        |  O    O  |  !!!
        |    !     |
        |   ###    |
        +----------+""",
}


def render(code: int, msg: str) -> None:
    name = STATE_NAMES.get(code, f"UNKNOWN(0x{code:02X})")
    frame = FRAMES.get(code, FRAMES[0x00])
    print(f'[BUDDY] state={name} msg="{msg}"')
    print(frame)
    sys.stdout.flush()


async def handle_event(request: web.Request) -> web.Response:
    body = await request.json()
    code = int(body.get("code", 0))
    msg = str(body.get("msg", ""))
    render(code, msg)
    return web.json_response({"ok": True, "code": code})


async def handle_health(_: web.Request) -> web.Response:
    return web.json_response({"ok": True})


def build_app() -> web.Application:
    app = web.Application()
    app.router.add_post("/event/notification", handle_event)
    app.router.add_post("/event/pretool", handle_event)
    app.router.add_post("/event/stop", handle_event)
    app.router.add_get("/health", handle_health)
    return app


def main() -> None:
    port = int(os.environ.get("FAKE_DEVICE_PORT", "9999"))
    print(f"[fake_device] listening on :{port} — POST /event/notification")
    web.run_app(build_app(), port=port, print=None)


if __name__ == "__main__":
    main()
