# Bridge owns the buddy state machine; firmware is a renderer

The bridge translates Claude Code hook events into a single-byte buddy state code (0x00–0x08) and writes it to the firmware over BLE; the firmware just renders the latest code received. We picked this over a firmware-resident state machine because bridge-side logic iterates in seconds (asyncio reload) versus ~30s per firmware reflash, and most "smart" behaviour we anticipate (debouncing, returning to prior activity after an alert clears, summarising tool context into a 30-char message) belongs near the source of truth — the hook payload — not on the device.

## Consequences

- State codes 0x00–0x7F are reserved for activity states; **0x80–0xFF is reserved for a future overlay/alert layer** so a v2 protocol (`[layer, code, msg…]`) can add an alert overlay without renumbering existing codes or busting the GATT schema. Do not consume the high bit for activity states.
- The bridge SHOULD remember the last activity-class state per session so it can re-emit it after a transient alert clears, even before the v2 overlay protocol exists.
- Changing the state-code numbering after firmware ships requires a GATT-schema bump (e.g. device renamed `ClaudeBuddyV2`) to invalidate the macOS BLE cache.
