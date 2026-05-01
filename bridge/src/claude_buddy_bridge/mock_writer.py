"""In-memory StatusWriter used by tests and `--mock-ble`."""

from __future__ import annotations


class MockStatusWriter:
    """Records every write so tests can assert on the payload sequence."""

    def __init__(self) -> None:
        self.writes: list[bytes] = []
        self.closed: bool = False

    async def write(self, payload: bytes) -> None:
        self.writes.append(payload)

    async def aclose(self) -> None:
        self.closed = True
