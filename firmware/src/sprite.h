#pragma once

#include <cstdint>

namespace buddy {

enum class Sprite : uint8_t {
  IDLE,
  THINKING,
  WORKING_BASH,
  WORKING_EDIT,
  WAITING,
  HAPPY,
  WORRIED,
  ALERT,
  UNKNOWN,
};

// Pure mapping from a state code (activity layer 0x00-0x7F) to a Sprite.
// Unknown codes fall back to Sprite::UNKNOWN so the renderer can show a
// debug glyph rather than silently picking IDLE.
Sprite sprite_for(uint8_t state_code);

const char* sprite_name(Sprite s);

}  // namespace buddy
