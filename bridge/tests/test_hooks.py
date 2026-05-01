from claude_buddy_bridge.hooks import MAX_MSG_BYTES, map_hook
from claude_buddy_bridge.state import (
    STATE_ALERT,
    STATE_HAPPY,
    STATE_IDLE,
    STATE_THINKING,
    STATE_WORKING_BASH,
    STATE_WORKING_EDIT,
)


def expect(event: dict) -> tuple[int, str]:
    """Assert the event mapped (i.e. wasn't ignored) and return it."""
    m = map_hook(event)
    assert m is not None, f"expected mapping, got None for {event!r}"
    return m


def test_notification_maps_to_alert_with_message() -> None:
    code, msg = expect({"hook_event_name": "Notification", "message": "needs you"})
    assert code == STATE_ALERT
    assert msg == "needs you"


def test_pretooluse_bash_carries_command() -> None:
    code, msg = expect(
        {
            "hook_event_name": "PreToolUse",
            "tool_name": "Bash",
            "tool_input": {"command": "npm test"},
        }
    )
    assert code == STATE_WORKING_BASH
    assert msg == "npm test"


def test_pretooluse_edit_carries_file_path() -> None:
    for tool in ("Edit", "Write", "MultiEdit", "NotebookEdit"):
        code, msg = expect(
            {
                "hook_event_name": "PreToolUse",
                "tool_name": tool,
                "tool_input": {"file_path": "/foo/bar.py"},
            }
        )
        assert code == STATE_WORKING_EDIT, f"{tool} should map to WORKING_EDIT"
        assert msg == "/foo/bar.py"


def test_pretooluse_other_tool_thinks() -> None:
    code, msg = expect({"hook_event_name": "PreToolUse", "tool_name": "Read"})
    assert code == STATE_THINKING
    assert msg == "Read"


def test_posttooluse_returns_to_thinking() -> None:
    code, msg = expect({"hook_event_name": "PostToolUse", "tool_name": "Bash"})
    assert code == STATE_THINKING
    assert msg == ""


def test_user_prompt_submit_is_thinking() -> None:
    code, _ = expect({"hook_event_name": "UserPromptSubmit"})
    assert code == STATE_THINKING


def test_stop_is_happy() -> None:
    code, _ = expect({"hook_event_name": "Stop"})
    assert code == STATE_HAPPY


def test_session_lifecycle_is_idle() -> None:
    assert expect({"hook_event_name": "SessionStart"})[0] == STATE_IDLE
    assert expect({"hook_event_name": "SessionEnd"})[0] == STATE_IDLE


def test_unknown_event_is_ignored() -> None:
    # We deliberately do NOT default unknowns to a state. A new hook
    # surface should fail visibly so we add an explicit mapping.
    assert map_hook({"hook_event_name": "PreCompact"}) is None
    assert map_hook({"hook_event_name": "SubagentStop"}) is None


def test_malformed_input_does_not_raise() -> None:
    assert map_hook({}) is None
    assert map_hook({"hook_event_name": 42}) is None  # type: ignore[arg-type]
    assert map_hook("string") is None  # type: ignore[arg-type]
    # Wrong-shape tool_input falls through gracefully (no command, no path).
    code, msg = expect(
        {"hook_event_name": "PreToolUse", "tool_name": "Bash", "tool_input": "oops"}
    )
    assert code == STATE_WORKING_BASH
    assert msg == ""


def test_long_message_is_truncated() -> None:
    big = "x" * 1000
    code, msg = expect({"hook_event_name": "Notification", "message": big})
    assert code == STATE_ALERT
    assert len(msg.encode("utf-8")) <= MAX_MSG_BYTES


def test_truncation_does_not_split_utf8() -> None:
    # Multi-byte chars near the boundary must round down, not produce
    # an invalid UTF-8 sequence on the wire.
    s = "é" * 100  # 2 bytes each = 200 bytes
    _, msg = expect({"hook_event_name": "Notification", "message": s})
    assert msg.encode("utf-8")  # round-trips without error
    assert len(msg.encode("utf-8")) <= MAX_MSG_BYTES
