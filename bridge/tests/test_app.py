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
