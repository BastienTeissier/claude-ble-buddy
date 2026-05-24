"""In-memory StatusWriter used by tests and `--mock-ble`."""

from __future__ import annotations

from .bleak_writer import NotConnected


class MockStatusWriter:
    """Records every write so tests can assert on the payload sequence.

    Mirrors the BleakStatusWriter's `is_connected` shape so the same
    `/health` and 503-on-disconnect code paths can be exercised without a
    radio. Toggle `connected = False` to simulate a dropped link.
    """

    def __init__(self) -> None:
        self.writes: list[bytes] = []
        self.gauge_writes: list[bytes] = []
        self.closed: bool = False
        self.connected: bool = True

    @property
    def is_connected(self) -> bool:
        return self.connected and not self.closed

    async def write(self, payload: bytes) -> None:
        if not self.is_connected:
            raise NotConnected("MockStatusWriter: link is down")
        self.writes.append(payload)

    async def write_gauge(self, payload: bytes) -> None:
        if not self.is_connected:
            raise NotConnected("MockStatusWriter: link is down")
        self.gauge_writes.append(payload)

    async def aclose(self) -> None:
        self.closed = True
