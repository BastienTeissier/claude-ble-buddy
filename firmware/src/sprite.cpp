#include "sprite.h"

namespace buddy {

Sprite sprite_for(uint8_t state_code) {
  switch (state_code) {
    case 0x00: return Sprite::IDLE;
    case 0x01: return Sprite::THINKING;
    case 0x02: return Sprite::WORKING_BASH;
    case 0x03: return Sprite::WORKING_EDIT;
    case 0x04: return Sprite::WAITING;
    case 0x05: return Sprite::HAPPY;
    case 0x06: return Sprite::WORRIED;
    case 0x07: return Sprite::ALERT;
    default:   return Sprite::UNKNOWN;
  }
}

const char* sprite_name(Sprite s) {
  switch (s) {
    case Sprite::IDLE:         return "IDLE";
    case Sprite::THINKING:     return "THINKING";
    case Sprite::WORKING_BASH: return "WORKING_BASH";
    case Sprite::WORKING_EDIT: return "WORKING_EDIT";
    case Sprite::WAITING:      return "WAITING";
    case Sprite::HAPPY:        return "HAPPY";
    case Sprite::WORRIED:      return "WORRIED";
    case Sprite::ALERT:        return "ALERT";
    case Sprite::UNKNOWN:      return "UNKNOWN";
  }
  return "UNKNOWN";
}

SpriteStyle sprite_style(Sprite s) {
  switch (s) {
    case Sprite::IDLE:
      return {color565( 80, 140, 200),  0, Mouth::NEUTRAL, false};
    case Sprite::THINKING:
      return {color565(160, 100, 220), -2, Mouth::NEUTRAL, false};
    case Sprite::WORKING_BASH:
      return {color565( 50, 200,  80), -1, Mouth::NEUTRAL, false};
    case Sprite::WORKING_EDIT:
      return {color565(255, 140,  40), -1, Mouth::NEUTRAL, false};
    case Sprite::WAITING:
      return {color565(240, 220,  60), -3, Mouth::NEUTRAL, true};
    case Sprite::HAPPY:
      return {color565( 80, 255, 120), -1, Mouth::SMILE,   false};
    case Sprite::WORRIED:
      return {color565(180,  80,  60),  3, Mouth::FROWN,   false};
    case Sprite::ALERT:
      return {color565(255,  50,  50), -4, Mouth::FROWN,   true};
    case Sprite::UNKNOWN:
      return {color565(255,   0, 255),  0, Mouth::NEUTRAL, false};
  }
  return {color565(255, 0, 255), 0, Mouth::NEUTRAL, false};
}

}  // namespace buddy
