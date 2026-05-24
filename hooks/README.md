# hooks/

Claude Code hook scripts that POST Hook events to the Bridge.

The wiring is **one script for everything**: `dispatch.py` forwards the
hook event JSON to the Bridge's `/event/hook` endpoint, and the Bridge
owns the hook → state mapping (ADR-0001). Adding a new hook means
adding an entry under that name in `settings.snippet.json` — no script
changes.

## Files

| File                    | Role                                                    |
| ----------------------- | ------------------------------------------------------- |
| `dispatch.py`           | reads hook JSON on stdin, POSTs to `/event/hook`        |
| `settings.snippet.json` | merge into `~/.claude/settings.json` to wire all hooks  |
| `statusline.snippet.sh` | append to `~/.claude/statusline.sh` to feed `/quota`    |

The script uses only the Python stdlib so the hook fires under macOS's
system `/usr/bin/python3` — no `uv run`, no venv activation. Errors are
swallowed (`timeout=0.5s`, `503` ignored): a hook must never block
Claude Code, so a downed Bridge means a missed event, not a stalled
session.

## Hook → state mapping (v1)

Implemented in `bridge/src/claude_buddy_bridge/hooks.py`. Unknown hook
events are intentionally **ignored** rather than defaulted, so adding a
new Claude Code hook surface forces an explicit mapping decision.

| Hook event         | Buddy state         | Message carried             |
| ------------------ | ------------------- | --------------------------- |
| `Notification`     | `STATE_ALERT`       | `event.message`             |
| `PreToolUse` Bash  | `STATE_WORKING_BASH`| `tool_input.command`        |
| `PreToolUse` Edit\*| `STATE_WORKING_EDIT`| `tool_input.file_path`      |
| `PreToolUse` other | `STATE_THINKING`    | `tool_name`                 |
| `PostToolUse`      | `STATE_THINKING`    | _empty_                     |
| `UserPromptSubmit` | `STATE_THINKING`    | _empty_                     |
| `Stop`             | `STATE_HAPPY`       | _empty_                     |
| `SessionStart/End` | `STATE_IDLE`        | _empty_                     |

\* `Edit`, `Write`, `MultiEdit`, `NotebookEdit`.

Per ADR-0001 the Bridge also re-emits the prior activity when the
on-board button tap arrives while the Buddy is in an alert pose
(`WAITING` / `ALERT`).

## Install

Merge `settings.snippet.json` into your Claude Code settings (project
or user scope). The `$CLAUDE_PROJECT_DIR` placeholder lets the same
snippet work from any clone — Claude Code expands it to the project
root at runtime.

Project scope (this repo only):

```bash
mkdir -p .claude
cp hooks/settings.snippet.json .claude/settings.local.json
```

User scope (all projects, point at this clone): add the contents of
`settings.snippet.json` under the top-level `hooks` key in
`~/.claude/settings.json`. Replace `$CLAUDE_PROJECT_DIR` with the
absolute path to this repo if you want this hook firing on every
project regardless of cwd.

## Test (no Claude Code session needed)

With the Bridge running (`uv run claude-buddy-bridge` from `bridge/`)
and the Buddy connected, fire a hook directly:

```bash
echo '{"session_id":"hook-test","hook_event_name":"PreToolUse","tool_name":"Bash","tool_input":{"command":"npm test"}}' \
  | /usr/bin/python3 hooks/dispatch.py
```

Expected within 500 ms:

- Bridge log: `push state=0x02 session=hook-test msg='npm test' bytes=…`
- `make monitor` (serial): `EVT state=0x02 msg="npm test"`

Then alert + clear:

```bash
echo '{"session_id":"hook-test","hook_event_name":"Notification","message":"needs you"}' \
  | /usr/bin/python3 hooks/dispatch.py
# Press the BOOT button on the Buddy -> serial should show EVT state=0x02 again.
```

If the Bridge is offline, the script exits 0 without printing anything
— that's intentional. Check `make monitor` and bridge logs to confirm.

## Develop without firmware

Run the Bridge with `--mock-ble` to iterate on hook logic with no board
attached.

## Quota gauges (statusline)

The two **Quota gauges** (5h, weekly) on the Buddy are fed by the JSON
Claude Code pipes into your statusline script — not by hook events
(Hook events don't carry `rate_limits`). Append `statusline.snippet.sh`
to your `~/.claude/statusline.sh` immediately before its `exit 0`. The
snippet reads the same `FIVE_PCT` / `FIVE_RESET` / `WEEK_PCT` /
`WEEK_RESET` shell variables the existing script already extracts, and
fires a backgrounded `curl` to `/quota` so the statusline never blocks.

Gauges only refresh while a Claude Code Session is open (the statusline
runs per Session). The firmware dims them after 10 minutes without a
fresh write — that's the documented "no Claude active" cue.
