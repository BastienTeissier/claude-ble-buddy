import pytest

from claude_buddy_bridge.mock_writer import MockStatusWriter
from claude_buddy_bridge.state import (
    STATE_ALERT,
    STATE_WORKING_BASH,
    BridgeState,
)


@pytest.fixture
def state() -> BridgeState:
    return BridgeState(writer=MockStatusWriter())


async def test_push_writes_encoded_payload(state: BridgeState) -> None:
    await state.push(STATE_WORKING_BASH, msg="npm test", session_id="s1")
    writer: MockStatusWriter = state.writer  # type: ignore[assignment]
    assert writer.writes == [b"\x02npm test"]


async def test_push_remembers_last_activity_per_session(state: BridgeState) -> None:
    await state.push(STATE_WORKING_BASH, msg="t", session_id="s1")
    await state.push(STATE_ALERT, msg="!", session_id="s1")  # transient alert
    # Per ADR-0001, the bridge remembers the prior activity so it can re-emit
    # it once the alert clears. v1 only stores activity-class codes.
    assert state.last_activity_per_session["s1"] == STATE_WORKING_BASH


async def test_alert_codes_do_not_overwrite_last_activity(state: BridgeState) -> None:
    await state.push(STATE_WORKING_BASH, session_id=None)
    await state.push(STATE_ALERT, session_id=None)
    assert state.last_activity_per_session[None] == STATE_WORKING_BASH


async def test_session_id_is_logged_but_not_routed(state: BridgeState) -> None:
    # ADR-0002: v1 is session-agnostic. Different session_ids share the
    # same Buddy; current_code reflects the last write regardless of source.
    await state.push(STATE_WORKING_BASH, msg="a", session_id="s1")
    await state.push(STATE_ALERT, msg="b", session_id="s2")
    assert state.current_code == STATE_ALERT
    assert state.current_msg == "b"
