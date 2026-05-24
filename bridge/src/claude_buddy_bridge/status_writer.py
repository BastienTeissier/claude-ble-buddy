"""StatusWriter abstraction.

Bridge code only ever sees this Protocol. Production wiring uses
`BleakStatusWriter`; tests and `--mock-ble` use `MockStatusWriter`.
"""

from __future__ import annotations

from typing import Protocol


class StatusWriter(Protocol):
    """Sink for payloads written to the Buddy. Two characteristics:

    - `write(payload)`        → Status (`...0002`): `[state_code, ...UTF-8 msg]`
    - `write_gauge(payload)`  → Gauge  (`...0004`): 11-byte quota payload
                                                    (see gauge.py, ADR-0003)
    """

    async def write(self, payload: bytes) -> None: ...

    async def write_gauge(self, payload: bytes) -> None: ...

    async def aclose(self) -> None: ...


def encode_status(code: int, msg: str = "") -> bytes:
    """Encode a state code + optional message into a Status payload."""
    if not 0 <= code <= 0xFF:
        raise ValueError(f"state code out of range: {code}")
    return bytes([code]) + msg.encode("utf-8")
