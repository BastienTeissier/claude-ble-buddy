"""aiohttp app exposing the Hook-event HTTP surface.

Two endpoints:

  POST /event/notification  {session_id?, code, msg?}
    Low-level: writes the given activity-layer code as a Status payload.
    Used by the harness, the manual-verify recipes, and anything that
    already speaks state codes. Returns 400 on bad code, 503 when the
    BLE link is down.

  POST /event/hook  <full Claude Code hook event JSON>
    High-level: runs the event through `hooks.map_hook` and pushes the
    resulting (code, msg). Returns {ok, ignored: true} for hook events
    we don't map (so a hook script can blindly forward everything).
"""

from __future__ import annotations

from aiohttp import web

from .bleak_writer import NotConnected
from .hooks import map_hook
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


async def _handle_hook(request: web.Request) -> web.Response:
    state: BridgeState = request.app["state"]
    try:
        event = await request.json()
    except ValueError:
        return web.json_response({"error": "invalid json"}, status=400)

    mapping = map_hook(event)
    if mapping is None:
        return web.json_response({"ok": True, "ignored": True})
    code, msg = mapping
    session_id = event.get("session_id") if isinstance(event, dict) else None
    if session_id is not None:
        session_id = str(session_id)

    try:
        await state.push(code, msg=msg, session_id=session_id)
    except NotConnected:
        return web.json_response({"error": "buddy disconnected"}, status=503)
    return web.json_response({"ok": True, "code": code})


async def _handle_health(request: web.Request) -> web.Response:
    state: BridgeState = request.app["state"]
    connected = bool(getattr(state.writer, "is_connected", True))
    return web.json_response({"ok": True, "connected": connected})


def build_app(state: BridgeState) -> web.Application:
    app = web.Application()
    app["state"] = state
    app.router.add_post("/event/notification", _handle_notification)
    app.router.add_post("/event/hook", _handle_hook)
    app.router.add_get("/health", _handle_health)
    return app
