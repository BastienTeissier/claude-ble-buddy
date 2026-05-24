# Quota gauges live on a separate BLE characteristic

The Buddy renders two **Quota gauges** (5h and weekly) alongside the snail. Gauge samples travel over a new BLE characteristic (`...0004`, `WRITE_NR`) on the existing service, with a fixed 11-byte payload `[version=0x01, 5h_pct, 5h_reset_secs_be(4), wk_pct, wk_reset_secs_be(4)]`. We picked this over stuffing gauges into the existing Status payload (either as a new state code in `0x80–0xFF` or as a sub-protocol inside the message field) because gauges are orthogonal to Activity/Alert state — they need to coexist with the current pose, not replace it — and because the `0x80–0xFF` range is already reserved for the future alert overlay layer (ADR-0001).

## Consequences

- The Bridge owns two parallel pieces of state: the activity-layer state machine (writes Status, characteristic `...0002`) and the gauge sampler (writes Gauge, characteristic `...0004`). Both are Session-agnostic in v1 (ADR-0002) — last sample wins.
- The Bridge converts `resets_at` (unix seconds) to `reset_secs_until_reset` (uint32 BE) at write time using its own wall clock. The firmware has no RTC and just decrements locally. This avoids any clock-sync protocol.
- `pct = 0xFF` is the "no data" sentinel; firmware renders no gauge in that case. The 10-minute staleness dim is a firmware-side decision based on `millis()` since last write.
- Adding a characteristic to an existing service is not the same as renumbering state codes (ADR-0001) — clients re-discover the service on connect, the service UUID is unchanged. The macOS BLE cache may still be sticky, in which case "forget this device" once is sufficient; a device rename is not required. If this turns out to be painful in practice, bumping the device name is the documented escape hatch.
- The version byte (`0x01`) lets us evolve the gauge payload (add a context-window gauge, change encodings) without another characteristic.
- Source of truth for gauge data is the Claude Code statusline JSON (`rate_limits.{five_hour,seven_day}.{used_percentage,resets_at}`). Hook events do not carry this data. The Bridge exposes `POST /quota` for the user's `statusline.sh` to call on every refresh — gauges therefore only refresh while a Claude Code Session is open. This is acceptable: when no Claude is running, the displayed countdown is just slightly stale.
