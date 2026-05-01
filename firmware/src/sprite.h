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

// Mouth shape on the snail body.
enum class Mouth : int8_t {
  NEUTRAL = 0,
  SMILE   = 1,
  FROWN   = -1,
};

// Visual style attached to each Sprite. Pure data so the mapping can be
// asserted in native unit tests (MV-1 distinguishability invariant).
//
//   shell_color : RGB565, the dominant state cue (the shell fills most of
//                 the canvas and is the colour your eye lands on first).
//   eyestalk_dy : pixel offset for both eye-stalks. Negative = raised, 0 =
//                 neutral, positive = drooped. Range covers IDLE/WORRIED at
//                 the relaxed end through ALERT at the high end.
//   mouth       : NEUTRAL / SMILE / FROWN.
//   pulse       : true if the shell radius should breathe on a tick — used
//                 by alert-class poses to draw the eye even from across the
//                 desk.
struct SpriteStyle {
  uint16_t shell_color;
  int8_t   eyestalk_dy;
  Mouth    mouth;
  bool     pulse;
};

constexpr uint16_t color565(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

SpriteStyle sprite_style(Sprite s);

}  // namespace buddy
