#!/usr/bin/env python3
"""Claude Code Notification hook → Bridge.

Reads the Hook event JSON from stdin, POSTs `STATE_ALERT` (0x07) plus the
notification message to the Bridge. Stdlib-only so it works with the
system Python (no uv/venv activation in the hook path). Errors are
swallowed: a hook must never block Claude Code, so a downed Bridge
results in a missed alert, never a stalled session.
"""

from __future__ import annotations

import json
import os
import sys
import urllib.error
import urllib.request

STATE_ALERT = 0x07
MAX_MSG_BYTES = 120  # keeps Status payload comfortably under BLE MTU


def main() -> int:
    try:
        event = json.load(sys.stdin)
    except json.JSONDecodeError:
        return 0  # malformed input — never block Claude Code

    msg = str(event.get("message", ""))
    msg_bytes = msg.encode("utf-8")[:MAX_MSG_BYTES]
    body = json.dumps(
        {
            "code": STATE_ALERT,
            "msg": msg_bytes.decode("utf-8", errors="ignore"),
            "session_id": event.get("session_id"),
        }
    ).encode("utf-8")

    port = os.environ.get("BRIDGE_PORT", "8765")
    req = urllib.request.Request(
        f"http://127.0.0.1:{port}/event/notification",
        data=body,
        headers={"Content-Type": "application/json"},
        method="POST",
    )
    try:
        urllib.request.urlopen(req, timeout=0.5).read()
    except (urllib.error.URLError, TimeoutError, OSError):
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
