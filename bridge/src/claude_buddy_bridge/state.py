"""Bridge-side state machine. The Bridge owns the Buddy state machine
(ADR-0001); the firmware just renders the latest payload it receives.

v1 is Session-agnostic (ADR-0002): we still parse and log `session_id` from
every Hook event so per-Session arbitration can be added later, but the
state-machine logic ignores it for routing decisions.
"""

from __future__ import annotations

import logging
from dataclasses import dataclass, field

from .status_writer import StatusWriter, encode_status

# Activity-layer state codes. Mirrors firmware/src/ble.h.
STATE_IDLE = 0x00
STATE_THINKING = 0x01
STATE_WORKING_BASH = 0x02
STATE_WORKING_EDIT = 0x03
STATE_WAITING = 0x04
STATE_HAPPY = 0x05
STATE_WORRIED = 0x06
STATE_ALERT = 0x07

ACTIVITY_RANGE = range(0x00, 0x80)  # 0x80-0xFF reserved for v2 alert overlay.

# In v1, alert *poses* live inside the activity range (CONTEXT.md). They're
# transient — they overwrite the current activity on the wire but the Bridge
# remembers the prior sustained activity so it can re-emit it once the alert
# clears (ADR-0001 consequence). This set names them so we can keep that
# memory clean.
ALERT_CODES: frozenset[int] = frozenset({STATE_WAITING, STATE_ALERT})

log = logging.getLogger(__name__)


@dataclass
class BridgeState:
    """Tracks the last activity-class state + message per session so an
    alert can be cleared back to the prior activity (ADR-0001 consequence).

    The dict is keyed by `session_id` for forward-compat with v2 per-Session
    arbitration; v1 routing reads from a single shared slot but keeps the
    per-session map populated.
    """

    writer: StatusWriter
    last_activity_per_session: dict[str | None, int] = field(default_factory=dict)
    last_activity_msg_per_session: dict[str | None, str] = field(default_factory=dict)
    current_code: int = STATE_IDLE
    current_msg: str = ""

    async def push(self, code: int, msg: str = "", session_id: str | None = None) -> bytes:
        """Encode + write a Status payload. Returns the bytes written."""
        if code in ACTIVITY_RANGE and code not in ALERT_CODES:
            self.last_activity_per_session[session_id] = code
            self.last_activity_msg_per_session[session_id] = msg
        self.current_code = code
        self.current_msg = msg
        payload = encode_status(code, msg)
        log.info(
            "push state=0x%02X session=%s msg=%r bytes=%d",
            code,
            session_id,
            msg,
            len(payload),
        )
        await self.writer.write(payload)
        return payload

    async def clear_alert(self, session_id: str | None = None) -> bytes | None:
        """Re-emit the prior activity if the Buddy is currently in an
        alert pose (WAITING / ALERT). No-op otherwise. Driven by the
        button-tap event from the Buddy (ADR-0001).

        v1 is session-agnostic (ADR-0002): we pick the most recently
        recorded **non-IDLE** activity across all sessions, falling back
        to IDLE if nothing meaningful was ever set. The on-connect IDLE
        reset would otherwise shadow real activities (it gets stored
        under `session_id=None`), which is the wrong thing to return to
        after an alert.
        """
        if self.current_code not in ALERT_CODES:
            return None

        prior_code = STATE_IDLE
        prior_msg = ""
        for sid in reversed(self.last_activity_per_session):
            c = self.last_activity_per_session[sid]
            if c != STATE_IDLE:
                prior_code = c
                prior_msg = self.last_activity_msg_per_session.get(sid, "")
                break

        log.info(
            "clear_alert: was=0x%02X -> prior=0x%02X msg=%r",
            self.current_code,
            prior_code,
            prior_msg,
        )
        return await self.push(prior_code, msg=prior_msg, session_id=session_id)
