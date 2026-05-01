# claude-buddy-bridge

macOS daemon that translates Claude Code Hook events into BLE writes to the
Buddy. See `../AGENTS.md` for the system overview, `../CONTEXT.md` for the
canonical vocabulary, and `../docs/adr/` for the architectural decisions.

## Install

```bash
cd bridge
uv sync --all-extras
```

The first time you run it, macOS will prompt for **Bluetooth** permission for
your terminal app. Grant it in **System Settings → Privacy & Security →
Bluetooth**.

## Run (development)

Foreground, with live logs (the recommended dev mode — Q10):

```bash
uv run claude-buddy-bridge
```

Without a flashed Buddy (HTTP only, no radio):

```bash
uv run claude-buddy-bridge --mock-ble
# or
MOCK_BLE=1 uv run claude-buddy-bridge
```

The Bridge listens on `BRIDGE_PORT` (default `8765`). All env vars come from
`../.env.example`; copy it to `.env` at the repo root and `set -a; . ./.env;
set +a` before launching.

## What it does

- Scans for the BLE peripheral named `BUDDY_DEVICE_NAME` (default
  `ClaudeBuddy`), connects, and supervises the link with exponential
  backoff (1, 2, 4, …, 30s). Survives Mac sleep/wake, board reflashes, and
  BLE flakiness.
- On every (re)connect, writes `STATE_IDLE` so a stale state from before
  the disconnect doesn't linger (ADR-0001 / Q8).
- Subscribes to the Event characteristic (`…0003`); incoming Event payloads
  are logged as `[tap] event=0xNN`. Step 6 will route taps to Bridge logic.
- Exposes:
  - `POST /event/notification` `{session_id?, code, msg?}` — writes a
    Status payload via the BLE link. Returns `200` with the encoded byte
    count, `400` if `code` is missing/invalid, `503` if the link is down.
  - `GET /health` — returns `{ok: true, connected: bool}`.

## Hooks

Claude Code hook scripts live in `../hooks/`. v1 ships one hook
(`Notification` → `STATE_ALERT`); see `../hooks/README.md` for the install
recipe and an end-to-end test you can run without a Claude Code session.

## Run (always-on) — TODO v1.5

Once the Bridge is stable, ship a launchd plist
(`~/Library/LaunchAgents/com.claude-buddy.bridge.plist`) with
`KeepAlive=true` and `RunAtLoad=true`, redirecting stdout to
`~/Library/Logs/claude-buddy/bridge.log`. Foreground for v1 keeps the
iteration loop tight.

## Tests

```bash
uv run pytest                # mock-only, fast
uv run pytest -m hardware    # requires flashed Buddy + USB serial
```

The hardware tests live in `tests/integration/` and assert that for every
v1 state code, a matching `EVT state=0xNN` line appears on the ESP32 serial
within 1 second of the BLE write.

## Architecture

| Module             | Role                                              |
| ------------------ | ------------------------------------------------- |
| `status_writer.py` | `StatusWriter` Protocol + `encode_status()`       |
| `mock_writer.py`   | in-memory writer for tests / `--mock-ble`         |
| `bleak_writer.py`  | the only file that touches `bleak`; supervisor    |
| `state.py`         | `BridgeState`, ADR-0001 prior-activity memory     |
| `app.py`           | aiohttp routes (Hook event → `state.push()`)      |
| `cli.py`           | entry point, `--mock-ble`, env-var config         |

The supervisor pattern lives in `BleakStatusWriter.run_forever()`. The HTTP
layer never blocks on BLE — `state.push()` raises `NotConnected` if the
link is down, which `app.py` translates to `503`. Hooks see a fast 503 and
keep moving.
