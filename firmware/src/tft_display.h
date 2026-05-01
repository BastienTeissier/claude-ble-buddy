#pragma once

#include <string>
#include <string_view>

#include "display.h"
#include "sprite.h"

class TFT_eSPI;

namespace buddy {

// Placeholder LCD renderer. Draws the sprite name + message as text on the
// TFT until real sprite assets land. Owns no state beyond the last drawn
// sprite/message so repeated calls with identical input are cheap.
class TftDisplay : public IDisplay {
 public:
  explicit TftDisplay(TFT_eSPI& tft) : tft_(tft) {}
  void setSprite(Sprite sprite) override;
  void setMessage(std::string_view msg) override;

 private:
  void redraw();

  TFT_eSPI&   tft_;
  Sprite      sprite_ = Sprite::IDLE;
  std::string msg_;
};

}  // namespace buddy
