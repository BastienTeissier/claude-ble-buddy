"""aiohttp app exposing the Hook-event HTTP surface.

Endpoints:

  POST /event/notification  {session_id?, code, msg?}
    Low-level: writes the given activity-layer code as a Status payload.
    Used by the harness, the manual-verify recipes, and anything that
    already speaks state codes. Returns 400 on bad code, 503 when the
    BLE link is down.

  POST /event/hook  <full Claude Code hook event JSON>
    High-level: runs the event through `hooks.map_hook` and pushes the
    resulting (code, msg). Returns {ok, ignored: true} for hook events
    we don't map (so a hook script can blindly forward everything).

  POST /quota  {five_pct?, five_reset_at?, week_pct?, week_reset_at?}
    Quota-gauge ingest. Source is the user's statusline.sh which posts
    on every refresh. Always 200 (even when BLE is down) — gauges are
    best-effort and fire-and-forget; the statusline doesn't want to know.
"""

from __future__ import annotations

from aiohttp import web

from .bleak_writer import NotConnected
from .gauge import GaugeSample, GaugeSampler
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


_QUOTA_FIELDS = ("five_pct", "five_reset_at", "week_pct", "week_reset_at")


def _coerce_quota_int(raw: object, field: str) -> int | None:
    """Accept int, null, or missing. Reject anything else with a 400."""
    if raw is None:
        return None
    # bool is an int subclass in Python; reject explicitly so {"five_pct": true}
    # doesn't sneak through as 1.
    if isinstance(raw, bool) or not isinstance(raw, int):
        raise ValueError(f"{field} must be an integer or null, got {type(raw).__name__}")
    return raw


async def _handle_quota(request: web.Request) -> web.Response:
    sampler: GaugeSampler = request.app["gauge_sampler"]
    try:
        body = await request.json()
    except ValueError:
        return web.json_response({"error": "invalid json"}, status=400)
    if not isinstance(body, dict):
        return web.json_response({"error": "body must be an object"}, status=400)

    try:
        values = {f: _coerce_quota_int(body.get(f), f) for f in _QUOTA_FIELDS}
    except ValueError as exc:
        return web.json_response({"error": str(exc)}, status=400)

    sample = GaugeSample(**values)
    _, written = await sampler.push(sample)
    connected = bool(getattr(sampler.writer, "is_connected", True))
    return web.json_response({"ok": True, "written": written, "connected": connected})


async def _handle_health(request: web.Request) -> web.Response:
    state: BridgeState = request.app["state"]
    connected = bool(getattr(state.writer, "is_connected", True))
    return web.json_response({"ok": True, "connected": connected})


def build_app(state: BridgeState, gauge_sampler: GaugeSampler | None = None) -> web.Application:
    app = web.Application()
    app["state"] = state
    app["gauge_sampler"] = gauge_sampler or GaugeSampler(state.writer)
    app.router.add_post("/event/notification", _handle_notification)
    app.router.add_post("/event/hook", _handle_hook)
    app.router.add_post("/quota", _handle_quota)
    app.router.add_get("/health", _handle_health)
    return app
