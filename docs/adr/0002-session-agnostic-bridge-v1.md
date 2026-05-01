# Session-agnostic Bridge for v1

The Bridge in v1 ignores `session_id` for state-machine purposes — last hook wins, regardless of which Claude Code Session emitted it. We picked this over per-Session arbitration (track Activity state per Session, surface the "primary" Session to the Buddy) because the 80% case is one user with one Claude at a time, the parallel-Session case is tolerable noise on an ambient device, and adding the Session map later is a single localised change in the Bridge.

## Consequences

- The Bridge MUST still parse and log `session_id` from every Hook event so when (or if) per-Session arbitration becomes necessary, the data is already there.
- A future v2 that introduces per-Session tracking does not require a protocol change — it lives entirely in the Bridge. No firmware reflash, no GATT cache bust.
- Rejected: a federated multi-Session display on the Buddy. One Buddy = one focal point; if multi-Session visibility matters, the right product is a menu-bar app, not a mascot.
