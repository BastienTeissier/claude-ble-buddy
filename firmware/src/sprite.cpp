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

}  // namespace buddy
