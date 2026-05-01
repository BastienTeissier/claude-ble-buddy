"""StatusWriter abstraction.

Bridge code only ever sees this Protocol. Production wiring uses
`BleakStatusWriter`; tests and `--mock-ble` use `MockStatusWriter`.
"""

from __future__ import annotations

from typing import Protocol


class StatusWriter(Protocol):
    """Sink for Status payloads written to the Buddy.

    A payload is `[state_code, ...UTF-8 message]` matching the GATT layout
    documented in firmware/src/ble.h.
    """

    async def write(self, payload: bytes) -> None: ...

    async def aclose(self) -> None: ...


def encode_status(code: int, msg: str = "") -> bytes:
    """Encode a state code + optional message into a Status payload."""
    if not 0 <= code <= 0xFF:
        raise ValueError(f"state code out of range: {code}")
    return bytes([code]) + msg.encode("utf-8")
