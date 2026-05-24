"""Quota gauge sampler. The Bridge owns the Quota gauge layer (ADR-0003);
the firmware just renders the latest payload it receives on the Gauge
characteristic.

Wire format (mirrors firmware/src/protocol.h, version 0x01):

  [version(1)=0x01, 5h_pct(1), 5h_reset_secs(u32 BE),
                    wk_pct(1), wk_reset_secs(u32 BE)]   = 11 bytes

`pct = 0xFF` means "no data" for that gauge. `reset_secs` is seconds-until-
reset computed at write time using the Bridge's wall clock — the firmware
has no RTC and decrements locally.

The sampler dedups against the last-written bytes so the chatty statusline
(POSTs every few seconds) only triggers a BLE write when something actually
changed.
"""

from __future__ import annotations

import logging
import struct
import time
from dataclasses import dataclass

from .bleak_writer import NotConnected
from .status_writer import StatusWriter

GAUGE_VERSION = 0x01
GAUGE_NO_DATA = 0xFF
GAUGE_PAYLOAD_LEN = 11

log = logging.getLogger(__name__)


@dataclass
class GaugeSample:
    """Latest sample from the Claude Code statusline JSON. Any field may be
    None if statusline didn't surface that window (e.g. no rate-limit
    headers yet)."""

    five_pct: int | None = None
    five_reset_at: int | None = None
    week_pct: int | None = None
    week_reset_at: int | None = None


def _encode_one(pct: int | None, reset_at: int | None, now: float) -> tuple[int, int]:
    if pct is None:
        return GAUGE_NO_DATA, 0
    pct_clamped = max(0, min(100, int(pct)))
    if reset_at is None:
        return pct_clamped, 0
    secs = max(0, int(reset_at) - int(now))
    secs = min(secs, 0xFFFFFFFF)
    return pct_clamped, secs


def encode_gauge(sample: GaugeSample, now: float) -> bytes:
    """Encode a sample into the 11-byte wire payload."""
    five_pct, five_secs = _encode_one(sample.five_pct, sample.five_reset_at, now)
    wk_pct, wk_secs = _encode_one(sample.week_pct, sample.week_reset_at, now)
    return struct.pack(">BBIBI", GAUGE_VERSION, five_pct, five_secs, wk_pct, wk_secs)


class GaugeSampler:
    """Tracks the last sample sent so identical re-POSTs from the statusline
    don't keep hammering the BLE link.

    `push()` swallows `NotConnected` — gauges are best-effort and the
    statusline fires-and-forgets; we don't want a dropped link to surface
    as a hook error or to clobber `last_bytes` (so when BLE comes back,
    the next changed sample still goes out).
    """

    def __init__(self, writer: StatusWriter) -> None:
        self.writer = writer
        self.last_bytes: bytes | None = None

    async def push(self, sample: GaugeSample) -> tuple[bytes, bool]:
        """Encode and write if changed. Returns (payload_bytes, written)."""
        payload = encode_gauge(sample, time.time())
        if payload == self.last_bytes:
            return payload, False
        try:
            await self.writer.write_gauge(payload)
        except NotConnected:
            log.info("gauge push: BLE down, will retry on next change")
            return payload, False
        log.info("gauge push bytes=%s", payload.hex())
        self.last_bytes = payload
        return payload, True
