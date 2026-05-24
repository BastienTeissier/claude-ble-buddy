# Manual verification gates

The harness covers everything except what the LCD actually shows and what the
button physically does. These checklists cover that gap. Run them whenever
firmware rendering, sprite assets, or the BLE event path changes.

## How to drive the device

With the Buddy flashed, paired, and the Bridge running on `--mock-ble=0` (or
swap to a small bleak script), all manual procedures use BLE writes via the
Bridge's HTTP API. Replace `$PORT` with `BRIDGE_PORT` from `.env`:

```bash
post() {
  curl -sS -X POST -H 'Content-Type: application/json' \
    -d "{\"code\": $1, \"msg\": \"$2\"}" \
    "http://127.0.0.1:$PORT/event/notification"
}
```

## MV-1 — Sprite legibility per state

For each of the 8 v1 state codes, send the payload and observe the LCD. Each
sprite must be **distinguishable from every other sprite at arm's length**.

```bash
for code in 0 1 2 3 4 5 6 7; do post $code "state-$code"; sleep 2; done
```

- [ ] `0x00 IDLE` — calm pose, no message overlay
- [ ] `0x01 THINKING` — eyestalks raised, distinct from IDLE
- [ ] `0x02 WORKING_BASH` — busy pose with bash-like cue
- [ ] `0x03 WORKING_EDIT` — busy pose visibly different from BASH
- [ ] `0x04 WAITING` — alert-class, attention-grabbing but not the same as ALERT
- [ ] `0x05 HAPPY` — clearly positive, no ambiguity with WORRIED
- [ ] `0x06 WORRIED` — clearly concerned, no ambiguity with ALERT
- [ ] `0x07 ALERT` — strongest visual interrupt of the set

## MV-2 — Animation smoothness

Hold a single state for 30 s and watch idle animation:

```bash
post 1 "thinking"; sleep 30
```

- [ ] No frame stalls > 200 ms
- [ ] No screen flicker, partial draws, or torn frames
- [ ] CPU/heap stable: `tail -n 50 firmware/.pio/build/.../monitor.log` shows
      no growing `DBG heap_free=` drift

## MV-3 — Rapid state changes (no flicker, no missed states)

```bash
for code in 0 1 2 3 4 5 6 7 6 5 4 3 2 1 0; do post $code ""; sleep 0.1; done
```

- [ ] Final visible state is `IDLE`
- [ ] No black screen / no LVGL panic
- [ ] Serial log shows one `EVT state=0xNN` per write, in order

## MV-4 — Alert clears back to prior activity (ADR-0001)

Once the Bridge re-emits the prior activity after an alert, this gates that
behaviour. Until then, this is a known-fail and should be marked TODO.

```bash
post 2 "npm test"; sleep 2
post 7 "permission needed"; sleep 4
# expected: bridge re-emits 0x02 here
```

- [ ] After ALERT clears, Buddy returns to `WORKING_BASH` with the same msg
- [ ] Serial log shows the second `EVT state=0x02` written by the Bridge

## MV-6 — Quota gauges (ADR-0003)

Drive the Gauge characteristic via `/quota`. Each row is a thin coloured
bar in the top strip, with percentage and countdown.

```bash
quota() {
  curl -sS -X POST -H 'Content-Type: application/json' \
    -d "{\"five_pct\":$1,\"five_reset_at\":$(($(date +%s)+$2)),\"week_pct\":$3,\"week_reset_at\":$(($(date +%s)+$4))}" \
    "http://127.0.0.1:$PORT/quota"
}
```

### MV-6a — Threshold colours

```bash
quota 50 7200   30 86400   # both green
sleep 3
quota 75 7200   80 86400   # both yellow
sleep 3
quota 95 600    92 3600    # both red
```

- [ ] Each step changes the bar colour exactly once (green / yellow / red)
- [ ] Bar fill width tracks the percentage roughly (1 px per percent)
- [ ] Snail pose and message band are unaffected by gauge writes

### MV-6b — Local countdown

```bash
quota 70 120   35 7200   # 2-min and 2-hour countdowns
```

- [ ] After 60 s the 5h row reads roughly `1m`
- [ ] After 120 s the 5h row reads `now`
- [ ] No flicker; the row redraws at ~1 Hz, the rest of the screen does not

### MV-6c — Staleness dim

```bash
quota 70 1800 35 86400
# wait 10+ minutes without any further /quota writes
```

- [ ] After ≥10 min both gauge bars and text dim to mid-grey
- [ ] A fresh `quota 70 1800 35 86400` (different payload) un-dims them

### MV-6d — Partial / missing gauge

```bash
curl -sS -X POST -H 'Content-Type: application/json' \
  -d '{"five_pct":42,"five_reset_at":null,"week_pct":null,"week_reset_at":null}' \
  "http://127.0.0.1:$PORT/quota"
```

- [ ] 5h row shows `42%` with `now` countdown, bar at 42%
- [ ] 7d row shows only the `7d` label, no bar, no percentage

## MV-5 — Button tap notify

Press the on-board button while connected. Observe the Bridge log.

- [ ] One `Event payload` `0x01` arrives per single press
- [ ] Long press / double press do **not** spam events (reserved codes 0x02/0x03)
- [ ] After tap, current Activity state still rendered (tap ≠ state change)

## Reporting

Paste the failing item ID (`MV-3`) plus the relevant serial log slice into
the issue / PR description. Don't say "doesn't work" — say which gate failed
and what the screen showed.
