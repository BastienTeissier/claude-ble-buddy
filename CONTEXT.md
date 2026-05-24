# Claude Buddy

A small ESP32-S3 desk companion that mirrors the lifecycle of a Claude Code session: shows what Claude is doing right now, alerts when it needs attention, and can send button taps back to acknowledge things.

## Language

**Buddy**:
The mascot character rendered on the ESP32's LCD. There is one Buddy per device. "The Buddy is THINKING" means the LCD is showing the THINKING pose right now.
_Visual identity (current)_: a snail — spiral shell + soft body + two eyestalks. Eyestalks carry alertness (extended/retracted), shell carries state colour, slime trail is the idle-animation cue. This is a taste choice, not a protocol contract — the sprites can be redrawn as a different character without touching the Bridge or the state codes.
_Avoid_: avatar, character, mascot (use Buddy as the canonical noun).

**Bridge**:
The macOS Python daemon that translates Claude Code hook events into BLE writes to the Buddy. The Bridge owns the state machine; the firmware is just a renderer (see ADR-0001).
_Avoid_: gateway, proxy, server, agent.

**Session**:
A single Claude Code conversation lifecycle, bracketed by `SessionStart` and `SessionEnd` hooks. In v1 the Bridge is **Session-agnostic** — last hook wins, regardless of which Session it came from. The Bridge logs `session_id` from every hook payload but does not branch on it. Per-Session arbitration is a v2 concern (see ADR-0002).
_Avoid_: conversation, run, chat.

**Activity state**:
A long-running pose the Buddy holds while Claude is doing something — `THINKING`, `WORKING_BASH`, `WORKING_EDIT`, `HAPPY`, `WORRIED`, plus `IDLE`. Encoded as a state code in the range `0x00–0x7F`. Persists until the next state code arrives.
_Avoid_: mode, status, pose (pose refers to the visual asset, not the logical state).

**Alert state**:
A transient pose that interrupts an Activity state to demand attention — `WAITING` (permission needed) and `ALERT` (notification). In v1 these overwrite the current Activity state and the Bridge re-emits the prior Activity state to "clear" them. In a future v2, they will become a separate **overlay** layer using state codes `0x80–0xFF` (see ADR-0001).
_Avoid_: alarm, prompt, interrupt.

**State code**:
The single byte at offset 0 of a Status payload written over BLE. `0x00–0x7F` is the Activity layer; `0x80–0xFF` is reserved for the future Alert overlay layer.
_Avoid_: opcode, command byte.

**Status payload** / **Event payload**:
Status payload = Bridge → Buddy, written to the Status characteristic; carries `[state_code, …UTF-8 message]`. Event payload = Buddy → Bridge, sent via the Event characteristic notify; carries `[event_code]` (e.g. `0x01` = tap).
_Avoid_: message, packet (too generic).

**Hook event**:
A Claude Code lifecycle event delivered to the Bridge via HTTP POST (`type: "http"` hook). Distinct from the Buddy's **Event payload** — Hook events flow Claude → Bridge, Event payloads flow Buddy → Bridge.
_Avoid_: callback, webhook, signal.

**Quota gauge**:
A persistent HUD element on the Buddy that shows a sampled numeric reading (`used_percentage` + `resets_at` countdown) for one of Claude Code's rate-limit windows. Orthogonal to **Activity state** and **Alert state** — gauges are visible *alongside* whatever pose the snail is in, not instead of it. There are two: the **5h gauge** (`rate_limits.five_hour`) and the **weekly gauge** (`rate_limits.seven_day`). Source of truth is the JSON Claude Code pipes into the user's statusline script, not the Hook event stream.
_Avoid_: usage bar, budget meter, limit indicator, status bar (these all drift toward "Activity state" or "Alert state").

## Relationships

- A **Session** produces a stream of **Hook events** to the **Bridge**.
- The **Bridge** translates each **Hook event** into a **State code** and writes a **Status payload** to the **Buddy**.
- The **Buddy** can emit an **Event payload** back to the **Bridge** (button tap, touch).
- Each **Session** has at most one current **Activity state** tracked by the **Bridge**; **Alert states** temporarily override it.
- The **Bridge** also tracks the latest sample of each **Quota gauge** independently of the **Activity state** / **Alert state** layer; gauges render alongside the snail, not in place of it.

## Flagged ambiguities

- "State" is overloaded: it can mean the **State code** (the byte on the wire), the **Activity state** (the logical layer), or the **Alert state** (the transient layer). When precision matters, qualify it.
- "Notification" is overloaded between Claude Code's `Notification` hook event and macOS notifications. Within this project, `Notification` always refers to the hook event unless otherwise qualified.

## Example dialogue

> **Dev:** "If `Notification` fires while the Buddy is `WORKING_BASH`, do we lose the `WORKING_BASH` state?"
> **Maintainer:** "In v1, yes — the **Alert state** `ALERT` overwrites the **Activity state** `WORKING_BASH`. The **Bridge** remembers the prior Activity state per **Session** and re-emits it once the user dismisses the alert (button tap or next `PreToolUse`). In v2 we'll split these into two layers using **State codes** `0x80+` for the overlay, so an Alert never destroys the underlying Activity."
