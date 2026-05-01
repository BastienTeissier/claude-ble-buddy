#!/usr/bin/env python3
"""Generic Claude Code hook → Bridge dispatcher.

Reads the hook event JSON from stdin and POSTs it verbatim to the
Bridge's `/event/hook` endpoint. The Bridge owns the hook→state mapping
(ADR-0001), so a single script handles every hook surface — settings
just needs an entry pointing at this file under each hook name.

Stdlib-only so the hook fires under macOS's system `/usr/bin/python3`
(no uv/venv activation in the hot path). Errors are swallowed: a hook
must never block Claude Code, so a downed Bridge means a missed event,
not a stalled session.
"""

from __future__ import annotations

import json
import os
import sys
import urllib.error
import urllib.request


def main() -> int:
    raw = sys.stdin.read()
    if not raw:
        return 0
    try:
        # Validate it's parseable JSON before forwarding so a malformed
        # event never reaches the Bridge as a 400.
        json.loads(raw)
    except json.JSONDecodeError:
        return 0

    port = os.environ.get("BRIDGE_PORT", "8765")
    req = urllib.request.Request(
        f"http://127.0.0.1:{port}/event/hook",
        data=raw.encode("utf-8"),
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
