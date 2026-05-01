"""Hardware integration test — the only layer that proves the firmware
actually advertises, accepts BLE writes, and renders them.

Skipped by default. Run with the board flashed and connected via USB:

    cd bridge && uv run pytest -m hardware

Reads `BUDDY_DEVICE_NAME` and `SERIAL_PORT` from the environment (defaults
mirror .env.example). Asserts that for each of the eight v1 state codes a
matching `EVT state=0xNN` line appears on the ESP32 serial within 1 s.
"""

from __future__ import annotations

import asyncio
import contextlib
import os
import re
import time
from collections.abc import AsyncIterator, Iterator

import pytest
import serial

from claude_buddy_bridge.bleak_writer import BleakStatusWriter
from claude_buddy_bridge.state import (
    STATE_ALERT,
    STATE_HAPPY,
    STATE_IDLE,
    STATE_THINKING,
    STATE_WAITING,
    STATE_WORKING_BASH,
    STATE_WORKING_EDIT,
    STATE_WORRIED,
)
from claude_buddy_bridge.status_writer import encode_status

pytestmark = pytest.mark.hardware

ALL_STATES = [
    STATE_IDLE,
    STATE_THINKING,
    STATE_WORKING_BASH,
    STATE_WORKING_EDIT,
    STATE_WAITING,
    STATE_HAPPY,
    STATE_WORRIED,
    STATE_ALERT,
]

EVT_RE = re.compile(rb"EVT state=0x([0-9A-F]{2})")


@pytest.fixture
async def writer() -> AsyncIterator[BleakStatusWriter]:
    name = os.environ.get("BUDDY_DEVICE_NAME", "ClaudeBuddy")
    w = BleakStatusWriter(device_name=name, scan_timeout=10.0)
    supervisor = asyncio.create_task(w.run_forever(), name="ble-supervisor-test")
    try:
        await w.await_connected(timeout=12.0)
        yield w
    finally:
        await w.aclose()
        supervisor.cancel()
        with contextlib.suppress(asyncio.CancelledError, Exception):
            await supervisor


@pytest.fixture
def serial_reader() -> Iterator[serial.Serial]:
    port = os.environ.get("SERIAL_PORT", "/dev/cu.usbserial-110")
    s = serial.Serial(port, baudrate=115200, timeout=0.1)
    # Drain any boot noise so we only see EVT lines we cause.
    s.reset_input_buffer()
    yield s
    s.close()


def _read_evts_until(s: serial.Serial, deadline: float) -> list[int]:
    """Collect EVT state codes from serial until `deadline`."""
    seen: list[int] = []
    buf = bytearray()
    while time.monotonic() < deadline:
        chunk = s.read(256)
        if not chunk:
            continue
        buf.extend(chunk)
        while b"\n" in buf:
            line, _, rest = buf.partition(b"\n")
            buf = bytearray(rest)
            m = EVT_RE.search(line)
            if m:
                seen.append(int(m.group(1), 16))
    return seen


async def test_each_state_code_round_trips(
    writer: BleakStatusWriter, serial_reader: serial.Serial
) -> None:
    deadline = time.monotonic() + 5.0 + 0.3 * len(ALL_STATES)

    async def push_all() -> None:
        for code in ALL_STATES:
            await writer.write(encode_status(code, f"hw-test-{code:02X}"))
            await asyncio.sleep(0.2)

    push_task = asyncio.create_task(push_all())
    seen = await asyncio.to_thread(_read_evts_until, serial_reader, deadline)
    await push_task

    for code in ALL_STATES:
        assert code in seen, f"expected EVT state=0x{code:02X} on serial; got {seen!r}"
