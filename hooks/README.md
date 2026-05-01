# hooks/

Claude Code hook scripts that POST Hook events to the Bridge.

v1 ships one hook end-to-end: `Notification` → Bridge → BLE → Buddy renders
`STATE_ALERT` (0x07). The remaining hooks (PreToolUse, Stop, …) land in
Step 6.

## Files

| File                    | Role                                                    |
| ----------------------- | ------------------------------------------------------- |
| `notification.py`       | reads Hook JSON on stdin, POSTs ALERT to the Bridge     |
| `settings.snippet.json` | merge into `~/.claude/settings.json` to wire the hook   |

The script uses only the Python stdlib so the hook fires under macOS's
system `/usr/bin/python3` — no `uv run`, no venv activation. Errors are
swallowed (`timeout=0.5s`, `503` ignored): a hook must never block Claude
Code, so a downed Bridge means a missed alert, not a stalled session.

## Install

Merge `settings.snippet.json` into your Claude Code settings (project or
user scope). The `$CLAUDE_PROJECT_DIR` placeholder lets the same snippet
work from any clone — Claude Code expands it to the project root at
runtime.

Project scope (this repo only):

```bash
mkdir -p .claude
cp hooks/settings.snippet.json .claude/settings.local.json
```

User scope (all projects, point at this clone):

```bash
# In ~/.claude/settings.json, add the contents of settings.snippet.json
# under the top-level "hooks" key. Replace $CLAUDE_PROJECT_DIR with the
# absolute path to this repo if you want this hook on every project.
```

## Test (no Claude Code session needed)

With the Bridge running (`uv run claude-buddy-bridge` from `bridge/`) and
the Buddy connected, fire the hook directly:

```bash
echo '{"session_id":"hook-test","hook_event_name":"Notification","message":"needs your attention"}' \
  | /usr/bin/python3 hooks/notification.py
```

Expected within 500 ms:

- Bridge log: `push state=0x07 session=hook-test msg='needs your attention' bytes=…`
- `make monitor` (serial): `EVT state=0x07 msg="needs your attention"`
- `curl http://127.0.0.1:8765/health` → `{"ok": true, "connected": true}`

If the Bridge is offline, the script exits 0 without printing anything —
that's intentional. Check `make monitor` and bridge logs to confirm.

## Develop without firmware

Run the Bridge with `--mock-ble` (or point hooks at `tools/fake_device.py`
on `FAKE_DEVICE_PORT`) to iterate on hook logic with no board attached.
