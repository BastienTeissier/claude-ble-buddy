#pragma once

#include <cstdint>
#include <string>

#include "protocol.h"
#include "sprite.h"

namespace buddy {

struct RenderIntent {
  Sprite      sprite = Sprite::IDLE;
  std::string message;
};

// Tracks the current activity (last state code in 0x00-0x7F) and message.
// Per ADR-0001, codes 0x80-0xFF are reserved for a future alert overlay layer.
// In v1 the bridge sends activity codes only and re-emits the prior activity
// to "clear" alerts, so the firmware does not need to remember alert vs
// activity here. The split is kept so v2 can layer overlays on top without
// touching the activity baseline.
class StateMachine {
 public:
  // Apply a parsed status payload. Invalid payloads are ignored.
  // Returns true if the visible render intent changed.
  bool apply(const StatusPayload& payload);

  RenderIntent intent() const;
  uint8_t      current_code() const { return current_code_; }

 private:
  uint8_t     current_code_ = 0x00;  // IDLE on boot
  std::string current_msg_;
};

}  // namespace buddy
