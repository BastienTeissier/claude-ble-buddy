"""Pure mapping from a Claude Code Hook event JSON to a Buddy state code.

The Bridge owns the Buddy state machine (ADR-0001), so all hook→state
logic lives here, in one place, testable without HTTP or BLE. The HTTP
layer (`app.py`) just calls `map_hook(event)` and pushes the result
through `BridgeState.push()`.

v1 maps these events:

  Notification        → STATE_ALERT          (event["message"])
  PreToolUse Bash     → STATE_WORKING_BASH   (the command)
  PreToolUse Edit*    → STATE_WORKING_EDIT   (the file path)
  PreToolUse other    → STATE_THINKING       (tool name)
  PostToolUse         → STATE_THINKING       (back to deliberation)
  UserPromptSubmit    → STATE_THINKING
  Stop                → STATE_HAPPY          (default; no error signal in v1)
  SessionStart        → STATE_IDLE
  SessionEnd          → STATE_IDLE

Anything else returns None and the caller leaves the current pose
intact. That's deliberate: surfacing a default for unknown events would
mask bugs where Claude Code adds a hook we haven't mapped yet.
"""

from __future__ import annotations

from .state import (
    STATE_ALERT,
    STATE_HAPPY,
    STATE_IDLE,
    STATE_THINKING,
    STATE_WORKING_BASH,
    STATE_WORKING_EDIT,
)

# Truncate any user-supplied message that ends up on the wire so the
# Status payload stays comfortably under the BLE MTU.
MAX_MSG_BYTES = 120

EDIT_TOOLS = frozenset({"Edit", "Write", "MultiEdit", "NotebookEdit"})
BASH_TOOLS = frozenset({"Bash"})


def _truncate(s: str) -> str:
    b = s.encode("utf-8")[:MAX_MSG_BYTES]
    return b.decode("utf-8", errors="ignore")


def _tool_input(event: dict) -> dict:
    raw = event.get("tool_input")
    return raw if isinstance(raw, dict) else {}


def map_hook(event: dict) -> tuple[int, str] | None:
    """Map one Claude Code hook event JSON to (state_code, msg).

    Returns None for events the Bridge intentionally ignores. Never
    raises — malformed events become None too, so a misbehaving hook can
    never crash the Bridge.
    """
    if not isinstance(event, dict):
        return None
    name = event.get("hook_event_name")
    if not isinstance(name, str):
        return None

    if name == "Notification":
        return STATE_ALERT, _truncate(str(event.get("message", "")))

    if name == "PreToolUse":
        tool = str(event.get("tool_name", ""))
        ti = _tool_input(event)
        if tool in BASH_TOOLS:
            return STATE_WORKING_BASH, _truncate(str(ti.get("command", "")))
        if tool in EDIT_TOOLS:
            return STATE_WORKING_EDIT, _truncate(str(ti.get("file_path", "")))
        return STATE_THINKING, _truncate(tool)

    if name in ("PostToolUse", "UserPromptSubmit"):
        return STATE_THINKING, ""

    if name == "Stop":
        return STATE_HAPPY, ""

    if name in ("SessionStart", "SessionEnd"):
        return STATE_IDLE, ""

    return None
