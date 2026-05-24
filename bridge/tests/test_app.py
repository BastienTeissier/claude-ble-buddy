from collections.abc import AsyncIterator

import pytest
from aiohttp.test_utils import TestClient, TestServer

from claude_buddy_bridge.app import build_app
from claude_buddy_bridge.mock_writer import MockStatusWriter
from claude_buddy_bridge.state import BridgeState


@pytest.fixture
async def client() -> AsyncIterator[TestClient]:
    writer = MockStatusWriter()
    state = BridgeState(writer=writer)
    app = build_app(state)
    app["_writer_for_tests"] = writer
    server = TestServer(app)
    async with TestClient(server) as c:
        yield c


async def test_post_notification_writes_payload(client: TestClient) -> None:
    resp = await client.post(
        "/event/notification",
        json={"session_id": "s1", "code": 7, "msg": "boom"},
    )
    assert resp.status == 200
    body = await resp.json()
    assert body == {"ok": True, "bytes": 5, "code": 7}

    writer: MockStatusWriter = client.app["_writer_for_tests"]
    assert writer.writes == [b"\x07boom"]


async def test_post_notification_missing_code_is_400(client: TestClient) -> None:
    resp = await client.post("/event/notification", json={"msg": "no code"})
    assert resp.status == 400


async def test_post_notification_returns_503_when_disconnected(client: TestClient) -> None:
    writer: MockStatusWriter = client.app["_writer_for_tests"]
    writer.connected = False
    resp = await client.post("/event/notification", json={"code": 1})
    assert resp.status == 503


async def test_health_reports_connected(client: TestClient) -> None:
    resp = await client.get("/health")
    assert resp.status == 200
    assert (await resp.json()) == {"ok": True, "connected": True}


async def test_health_reports_disconnected(client: TestClient) -> None:
    writer: MockStatusWriter = client.app["_writer_for_tests"]
    writer.connected = False
    resp = await client.get("/health")
    assert (await resp.json()) == {"ok": True, "connected": False}


async def test_post_hook_pretooluse_bash(client: TestClient) -> None:
    resp = await client.post(
        "/event/hook",
        json={
            "hook_event_name": "PreToolUse",
            "tool_name": "Bash",
            "tool_input": {"command": "npm test"},
            "session_id": "s1",
        },
    )
    assert resp.status == 200
    body = await resp.json()
    assert body == {"ok": True, "code": 0x02}

    writer: MockStatusWriter = client.app["_writer_for_tests"]
    assert writer.writes == [b"\x02npm test"]


async def test_post_hook_unknown_event_is_ignored(client: TestClient) -> None:
    resp = await client.post(
        "/event/hook", json={"hook_event_name": "PreCompact"}
    )
    assert resp.status == 200
    body = await resp.json()
    assert body == {"ok": True, "ignored": True}

    writer: MockStatusWriter = client.app["_writer_for_tests"]
    assert writer.writes == []


async def test_post_hook_returns_503_when_disconnected(client: TestClient) -> None:
    writer: MockStatusWriter = client.app["_writer_for_tests"]
    writer.connected = False
    resp = await client.post(
        "/event/hook", json={"hook_event_name": "Notification", "message": "x"}
    )
    assert resp.status == 503


async def test_post_hook_invalid_json_is_400(client: TestClient) -> None:
    resp = await client.post(
        "/event/hook",
        data=b"not json",
        headers={"Content-Type": "application/json"},
    )
    assert resp.status == 400


async def test_post_quota_writes_11_byte_payload(client: TestClient) -> None:
    resp = await client.post(
        "/quota",
        json={
            "five_pct": 70,
            "five_reset_at": 9_999_999_999,
            "week_pct": 35,
            "week_reset_at": 9_999_999_999,
        },
    )
    assert resp.status == 200
    body = await resp.json()
    assert body["ok"] is True
    assert body["written"] is True

    writer: MockStatusWriter = client.app["_writer_for_tests"]
    assert len(writer.gauge_writes) == 1
    assert len(writer.gauge_writes[0]) == 11
    assert writer.gauge_writes[0][0] == 0x01  # version


async def test_post_quota_missing_fields_use_no_data_sentinel(client: TestClient) -> None:
    resp = await client.post("/quota", json={})
    assert resp.status == 200

    writer: MockStatusWriter = client.app["_writer_for_tests"]
    payload = writer.gauge_writes[0]
    # bytes 1 and 6 are the two percentage fields; both should be 0xFF.
    assert payload[1] == 0xFF
    assert payload[6] == 0xFF


async def test_post_quota_dedupes_identical_calls(client: TestClient) -> None:
    body = {"five_pct": 70, "five_reset_at": None, "week_pct": 35, "week_reset_at": None}
    r1 = await client.post("/quota", json=body)
    r2 = await client.post("/quota", json=body)
    assert (await r1.json())["written"] is True
    assert (await r2.json())["written"] is False

    writer: MockStatusWriter = client.app["_writer_for_tests"]
    assert len(writer.gauge_writes) == 1


async def test_post_quota_400_on_non_int_field(client: TestClient) -> None:
    resp = await client.post("/quota", json={"five_pct": "seventy"})
    assert resp.status == 400


async def test_post_quota_400_on_bool_field(client: TestClient) -> None:
    # bool is an int subclass — reject explicitly so {"five_pct": true}
    # doesn't sneak through as 1.
    resp = await client.post("/quota", json={"five_pct": True})
    assert resp.status == 400


async def test_post_quota_ok_when_disconnected(client: TestClient) -> None:
    # /quota is fire-and-forget for the statusline. Stay 200 even if BLE
    # is down — just report connected:false in the body.
    writer: MockStatusWriter = client.app["_writer_for_tests"]
    writer.connected = False
    resp = await client.post("/quota", json={"five_pct": 70})
    assert resp.status == 200
    body = await resp.json()
    assert body["connected"] is False
    assert body["written"] is False
