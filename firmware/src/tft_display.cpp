#include "tft_display.h"

#include <TFT_eSPI.h>

namespace buddy {

void TftDisplay::setSprite(Sprite sprite) {
  if (sprite_ == sprite) return;
  sprite_ = sprite;
  redraw();
}

void TftDisplay::setMessage(std::string_view msg) {
  if (msg_ == msg) return;
  msg_.assign(msg.data(), msg.size());
  redraw();
}

void TftDisplay::redraw() {
  tft_.fillScreen(TFT_BLACK);
  tft_.setTextColor(TFT_WHITE, TFT_BLACK);
  tft_.setTextDatum(MC_DATUM);
  tft_.drawString(sprite_name(sprite_), 160, 60, 4);
  if (!msg_.empty()) {
    tft_.drawString(msg_.c_str(), 160, 110, 2);
  }
}

}  // namespace buddy
