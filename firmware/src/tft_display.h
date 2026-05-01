#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "display.h"
#include "sprite.h"

class TFT_eSPI;

namespace buddy {

// LCD renderer for the snail Buddy. Draws each Sprite with TFT_eSPI
// primitives — shell (state colour), body, eyestalks, mouth, slime trail.
//
// Direct rendering, no back-buffer: full redraw only on sprite/message
// change; tick() drives small partial redraws (eyestalk sway, alert
// pulse) that touch <2KB of pixels each frame so MV-2 stays smooth.
class TftDisplay : public IDisplay {
 public:
  explicit TftDisplay(TFT_eSPI& tft) : tft_(tft) {}
  void setSprite(Sprite sprite) override;
  void setMessage(std::string_view msg) override;
  void tick(uint32_t ms_since_boot) override;

 private:
  void renderFull();
  void renderEyestalks(int dy_anim);
  void renderShellPulse(int dr_anim);

  TFT_eSPI&   tft_;
  Sprite      sprite_ = Sprite::IDLE;
  std::string msg_;
  bool        dirty_           = true;
  uint32_t    last_tick_ms_    = 0;
  int         last_eyestalk_dy_ = 0;
  int         last_pulse_dr_    = 0;
};

}  // namespace buddy
