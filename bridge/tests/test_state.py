import pytest

from claude_buddy_bridge.mock_writer import MockStatusWriter
from claude_buddy_bridge.state import (
    STATE_ALERT,
    STATE_IDLE,
    STATE_WAITING,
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


async def test_clear_alert_reemits_prior_activity_with_msg(state: BridgeState) -> None:
    await state.push(STATE_WORKING_BASH, msg="npm test", session_id="s1")
    await state.push(STATE_ALERT, msg="permission?", session_id="s1")
    writer: MockStatusWriter = state.writer  # type: ignore[assignment]
    writer.writes.clear()

    payload = await state.clear_alert(session_id="s1")

    assert payload == b"\x02npm test"
    assert writer.writes == [b"\x02npm test"]
    assert state.current_code == STATE_WORKING_BASH
    assert state.current_msg == "npm test"


async def test_clear_alert_is_noop_when_not_alerting(state: BridgeState) -> None:
    await state.push(STATE_WORKING_BASH, msg="ok", session_id="s1")
    writer: MockStatusWriter = state.writer  # type: ignore[assignment]
    writer.writes.clear()

    payload = await state.clear_alert(session_id="s1")

    assert payload is None
    assert writer.writes == []
    assert state.current_code == STATE_WORKING_BASH


async def test_clear_alert_falls_back_to_idle_when_no_prior(state: BridgeState) -> None:
    # Buddy alerts before any activity has been recorded.
    await state.push(STATE_WAITING, msg="hello?", session_id="s1")

    payload = await state.clear_alert(session_id="s1")

    assert payload == b"\x00"
    assert state.current_code == STATE_IDLE


async def test_clear_alert_falls_back_across_sessions(state: BridgeState) -> None:
    # Activity recorded under session A; alert + tap arrive with session B.
    # v1 is session-agnostic — the tap should still resurrect A's activity.
    await state.push(STATE_WORKING_BASH, msg="from-A", session_id="A")
    await state.push(STATE_ALERT, msg="!", session_id="B")

    payload = await state.clear_alert(session_id="B")

    assert payload == b"\x02from-A"
    assert state.current_code == STATE_WORKING_BASH
    assert state.current_msg == "from-A"


async def test_clear_alert_skips_idle_baseline(state: BridgeState) -> None:
    # The on-connect IDLE reset (ADR-0001 / Q8) is recorded under
    # session_id=None. Without skipping IDLE, that entry would shadow a
    # real activity recorded under another session and the tap would
    # return the Buddy to IDLE instead of resuming work.
    await state.push(STATE_IDLE, msg="", session_id=None)
    await state.push(STATE_WORKING_BASH, msg="resume me", session_id="real")
    await state.push(STATE_ALERT, msg="boom", session_id=None)

    payload = await state.clear_alert(session_id=None)

    assert payload == b"\x02resume me"
    assert state.current_code == STATE_WORKING_BASH
    assert state.current_msg == "resume me"
