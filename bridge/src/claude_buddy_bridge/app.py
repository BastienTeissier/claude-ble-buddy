"""aiohttp app exposing the Hook-event HTTP surface.

v1 ships with a single generic endpoint `POST /event/notification` that takes
`{session_id, code, msg}` and writes the payload through the configured
StatusWriter. Mapping richer Hook payloads (PreToolUse, Stop, ...) onto state
codes is the next PR; the harness only needs the abstraction proven.
"""

from __future__ import annotations

from aiohttp import web

from .bleak_writer import NotConnected
from .state import BridgeState


async def _handle_notification(request: web.Request) -> web.Response:
    state: BridgeState = request.app["state"]
    body = await request.json()

    try:
        code = int(body["code"])
    except (KeyError, TypeError, ValueError):
        return web.json_response({"error": "missing or invalid 'code'"}, status=400)

    msg = str(body.get("msg", ""))
    session_id = body.get("session_id")
    if session_id is not None:
        session_id = str(session_id)

    try:
        payload = await state.push(code, msg=msg, session_id=session_id)
    except NotConnected:
        return web.json_response({"error": "buddy disconnected"}, status=503)
    return web.json_response({"ok": True, "bytes": len(payload), "code": code})


async def _handle_health(request: web.Request) -> web.Response:
    state: BridgeState = request.app["state"]
    connected = bool(getattr(state.writer, "is_connected", True))
    return web.json_response({"ok": True, "connected": connected})


def build_app(state: BridgeState) -> web.Application:
    app = web.Application()
    app["state"] = state
    app.router.add_post("/event/notification", _handle_notification)
    app.router.add_get("/health", _handle_health)
    return app
