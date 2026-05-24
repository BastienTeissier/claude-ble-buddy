import struct

import pytest

from claude_buddy_bridge.gauge import (
    GAUGE_NO_DATA,
    GAUGE_PAYLOAD_LEN,
    GAUGE_VERSION,
    GaugeSample,
    GaugeSampler,
    encode_gauge,
)
from claude_buddy_bridge.mock_writer import MockStatusWriter


def _unpack(payload: bytes) -> tuple[int, int, int, int, int]:
    assert len(payload) == GAUGE_PAYLOAD_LEN
    return struct.unpack(">BBIBI", payload)


def test_encode_full_sample() -> None:
    now = 1_000_000.0
    sample = GaugeSample(
        five_pct=70,
        five_reset_at=1_000_000 + 3600,
        week_pct=35,
        week_reset_at=1_000_000 + 7 * 86400,
    )
    ver, fp, fs, wp, ws = _unpack(encode_gauge(sample, now))
    assert ver == GAUGE_VERSION
    assert (fp, fs) == (70, 3600)
    assert (wp, ws) == (35, 7 * 86400)


def test_encode_no_data_sentinels() -> None:
    payload = encode_gauge(GaugeSample(), now=0.0)
    ver, fp, fs, wp, ws = _unpack(payload)
    assert ver == GAUGE_VERSION
    assert (fp, fs) == (GAUGE_NO_DATA, 0)
    assert (wp, ws) == (GAUGE_NO_DATA, 0)


def test_encode_clamps_negative_countdown_to_zero() -> None:
    # reset_at is in the past — secs should clamp to 0, never wrap to a
    # huge u32.
    sample = GaugeSample(five_pct=90, five_reset_at=100)
    _, _, fs, _, _ = _unpack(encode_gauge(sample, now=10_000.0))
    assert fs == 0


def test_encode_clamps_pct_into_0_100() -> None:
    over = encode_gauge(GaugeSample(five_pct=250), now=0.0)
    under = encode_gauge(GaugeSample(five_pct=-5), now=0.0)
    assert over[1] == 100
    assert under[1] == 0


def test_encode_pct_only_no_reset() -> None:
    # statusline may know the percentage but not the reset; encode as
    # secs=0, not as the no-data sentinel.
    _, fp, fs, _, _ = _unpack(encode_gauge(GaugeSample(five_pct=42), now=0.0))
    assert (fp, fs) == (42, 0)


def test_encode_handles_weekly_window_exceeding_u16() -> None:
    # 7 days = 604800 s overflows u16; must fit in u32 cleanly.
    sample = GaugeSample(week_pct=10, week_reset_at=604_800)
    _, _, _, wp, ws = _unpack(encode_gauge(sample, now=0.0))
    assert (wp, ws) == (10, 604_800)


async def test_sampler_writes_once_when_pushed_twice_identical() -> None:
    writer = MockStatusWriter()
    sampler = GaugeSampler(writer)
    sample = GaugeSample(five_pct=70, five_reset_at=None)

    _, w1 = await sampler.push(sample)
    _, w2 = await sampler.push(sample)

    assert w1 is True
    assert w2 is False
    assert len(writer.gauge_writes) == 1


async def test_sampler_writes_again_when_payload_changes() -> None:
    writer = MockStatusWriter()
    sampler = GaugeSampler(writer)

    await sampler.push(GaugeSample(five_pct=70))
    await sampler.push(GaugeSample(five_pct=71))

    assert len(writer.gauge_writes) == 2


async def test_sampler_swallows_not_connected() -> None:
    # When BLE is down we must not raise — gauges are best-effort and the
    # statusline POST is fire-and-forget. Also: don't update last_bytes,
    # so the next push retries.
    writer = MockStatusWriter()
    writer.connected = False
    sampler = GaugeSampler(writer)

    _, written = await sampler.push(GaugeSample(five_pct=70))
    assert written is False
    assert sampler.last_bytes is None

    writer.connected = True
    _, written2 = await sampler.push(GaugeSample(five_pct=70))
    assert written2 is True
    assert len(writer.gauge_writes) == 1


@pytest.mark.parametrize("pct_in,pct_out", [(0, 0), (100, 100), (50, 50)])
def test_encode_boundaries(pct_in: int, pct_out: int) -> None:
    _, fp, _, _, _ = _unpack(encode_gauge(GaugeSample(five_pct=pct_in), now=0.0))
    assert fp == pct_out
