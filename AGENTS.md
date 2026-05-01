# AGENTS.md — Claude Buddy

Read this first if you're an AI agent (or a human dropping in cold). It tells
you the layered architecture, where the abstraction boundaries are, and which
tests run where.

For domain language and decisions, see `CONTEXT.md` and `docs/adr/`.

## Layered architecture

```
Claude Code  --HTTP-->  Bridge (macOS, Python)  --BLE-->  Buddy (ESP32-S3)
   hooks/                  bridge/                          firmware/
```

Three workstreams. Each is independently testable thanks to the harness.

### Bridge owns the state machine (ADR-0001)

The Bridge translates Hook events into a single-byte state code + UTF-8
message and writes a Status payload to the Buddy. The firmware just renders
the latest payload. **Do not put state-machine logic in firmware.**

### v1 is Session-agnostic (ADR-0002)

The Bridge logs `session_id` from every Hook event but does not branch on it
for routing. Per-Session arbitration is a v2 concern.

## Abstraction boundaries (where to add code)

### firmware/src/

| Module             | Touches hardware? | What lives here                              |
| ------------------ | ----------------- | -------------------------------------------- |
| `protocol.{h,cpp}` | No                | parse Status payload bytes → `StatusPayload` |
| `state_machine.*`  | No                | apply payload, expose `RenderIntent`         |
| `sprite.*`         | No                | state code → `Sprite` enum mapping           |
| `display.h`        | No (interface)    | `IDisplay` abstraction                       |
| `tft_display.*`    | Yes (LVGL/TFT)    | only file that calls `TFT_eSPI`              |
| `ble.*`            | Yes (NimBLE)      | only file that calls NimBLE                  |
| `logger.h`         | Yes (Serial)      | structured `LOG_EVT/LOG_BLE/LOG_DBG`         |
| `main.cpp`         | Yes               | wiring only                                  |

Pure-logic modules **must not** include `Arduino.h`, `TFT_eSPI.h`, or
`NimBLEDevice.h` — that breaks the native test env.

### bridge/src/claude_buddy_bridge/

| Module            | What lives here                                   |
| ----------------- | ------------------------------------------------- |
| `status_writer.py`| `StatusWriter` Protocol + `encode_status()`       |
| `mock_writer.py`  | in-memory writer for tests + `--mock-ble`         |
| `bleak_writer.py` | the only file that touches `bleak`                |
| `state.py`        | `BridgeState`, ADR-0001 prior-activity memory     |
| `app.py`          | aiohttp routes (Hook event → `state.push()`)      |
| `cli.py`          | entry point, `--mock-ble`, env-var config         |

## Test matrix

| Concern                            | Command                                        | Hardware? |
| ---------------------------------- | ---------------------------------------------- | --------- |
| Firmware pure-logic (protocol etc.)| `cd firmware && uv run pio test -e native`     | No        |
| Firmware ESP32 build               | `cd firmware && uv run pio run`                | No        |
| Bridge lint / type / unit          | `cd bridge && uv run pytest`                   | No        |
| Bridge ↔ Buddy end-to-end          | `cd bridge && uv run pytest -m hardware`       | **Yes**   |
| Visual / animation / button feel   | `docs/manual-verify.md`                        | **Yes**   |

`make check` runs every No-hardware step in order, halting on first failure.
`make check-hw` runs the Yes-hardware tests. Run `make check` after every
meaningful change.

## Observability — what Claude Code can see

1. **Native unit tests** (text pass/fail in seconds).
2. **Structured serial log** (`[t=ms] EVT state=0xNN msg="…"`) — `make
   monitor` opens it, `pio device monitor --filter log2file` writes a file
   you can `tail`.
3. **Hardware integration test** asserts EVT lines appear after BLE writes.
4. **Fake device** (`make fake-device`) — same HTTP API as the Bridge, prints
   ASCII-art frames; lets hooks be developed without firmware.

What Claude Code **cannot** see: the LCD itself, BLE radio behaviour, the
button. Those live in `docs/manual-verify.md` and require a human.

## Conventional commit prefixes

Use one prefix per commit so it's easy to revert a layer in isolation.

| Prefix     | Scope                                       |
| ---------- | ------------------------------------------- |
| `fw:`      | anything under `firmware/`                  |
| `bridge:`  | anything under `bridge/`                    |
| `hooks:`   | anything under `hooks/`                     |
| `tools:`   | `tools/` (e.g. `fake_device.py`)            |
| `build:`   | root `Makefile`, `scripts/`, CI             |
| `docs:`    | `CONTEXT.md`, `AGENTS.md`, `docs/`          |
| `chore:`   | dotfiles, `.env.example`, gitignore tweaks  |

## Environment

Copy `.env.example` to `.env` and source it. Variables:

| Var                  | Default            | Used by                |
| -------------------- | ------------------ | ---------------------- |
| `BUDDY_DEVICE_NAME`  | `ClaudeBuddy`      | bridge, hw tests       |
| `BRIDGE_PORT`        | `8765`             | bridge, hooks          |
| `FAKE_DEVICE_PORT`   | `9999`             | `tools/fake_device.py` |
| `MOCK_BLE`           | `0`                | bridge `--mock-ble`    |
| `SERIAL_PORT`        | `/dev/cu.usbserial-110` | hw tests, `flash.sh` |
