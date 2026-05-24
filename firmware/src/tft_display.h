#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "display.h"
#include "protocol.h"
#include "sprite.h"

class TFT_eSPI;

namespace buddy {

// LCD renderer for the snail Buddy. Draws a small hand-drawn ASCII snail
// (12×5 char cells, 3 frames) using the on-chip GLCD font, recoloured per
// state so the shell-class chars take `style.shell_color`.
//
// Direct rendering, no back-buffer: full redraw on sprite/message change;
// tick() advances the animation frame at 4 fps and redraws only the snail
// box. A top strip renders the two Quota gauges (ADR-0003); their
// countdowns decrement locally once per second.
class TftDisplay : public IDisplay {
 public:
  explicit TftDisplay(TFT_eSPI& tft) : tft_(tft) {}
  void setSprite(Sprite sprite) override;
  void setMessage(std::string_view msg) override;
  void setGauges(const GaugePayload& gauges) override;
  void tick(uint32_t ms_since_boot) override;

 private:
  void renderFull();
  void renderFrame(int frame_idx);
  void renderGauges(uint32_t ms_since_boot);

  TFT_eSPI&    tft_;
  Sprite       sprite_ = Sprite::IDLE;
  std::string  msg_;
  bool         dirty_         = true;
  uint32_t     last_tick_ms_  = 0;
  int          last_frame_    = -1;

  GaugePayload gauges_{};
  bool         has_gauges_              = false;
  uint32_t     gauges_set_at_ms_        = 0;
  uint32_t     last_gauge_render_ms_    = 0;
  bool         gauges_dirty_            = false;
};

}  // namespace buddy
