# --- Claude Buddy quotas ---
# Append this block to ~/.claude/statusline.sh (immediately before `exit 0`).
# It forwards the four rate-limit numbers Claude Code pipes into the
# statusline JSON to the Bridge's /quota route. The Bridge encodes them
# into the 11-byte Gauge payload and pushes to the Buddy.
#
# Backgrounded with `&` so a slow/down Bridge never delays the prompt.
# `--max-time` short-circuits the curl if the Bridge isn't listening.
# All four fields are JSON null when missing — the Bridge translates that
# to the no-data sentinel (gauge dims after 10 min without a fresh write).
if command -v curl >/dev/null 2>&1; then
    curl -sS --max-time 0.2 -X POST \
        "http://127.0.0.1:${BRIDGE_PORT:-8765}/quota" \
        -H 'Content-Type: application/json' \
        -d "{
            \"five_pct\":       ${FIVE_PCT:-null},
            \"five_reset_at\":  ${FIVE_RESET:-null},
            \"week_pct\":       ${WEEK_PCT:-null},
            \"week_reset_at\":  ${WEEK_RESET:-null}
        }" >/dev/null 2>&1 &
fi
# --- end Claude Buddy quotas ---
