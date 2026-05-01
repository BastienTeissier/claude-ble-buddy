#include "tft_display.h"

#include <TFT_eSPI.h>

#include <cmath>

namespace buddy {

namespace {

// Canvas (rotation 1 → landscape).
constexpr int W = 320;
constexpr int H = 170;

// Snail anchor points. Tuned by eye on the 320x170 display.
constexpr int BODY_CX = 160;
constexpr int BODY_CY = 118;
constexpr int BODY_RX = 104;
constexpr int BODY_RY = 22;

constexpr int SHELL_CX     = 200;
constexpr int SHELL_CY     = 90;
constexpr int SHELL_R      = 42;

constexpr int STALK_LX     = 130;  // left stalk base x
constexpr int STALK_RX     = 152;  // right stalk base x
constexpr int STALK_BASE_Y = 96;
constexpr int STALK_LEN_BASE = 26;

// Region erased + redrawn during eyestalk animation. Covers both stalks
// at maximum extension plus a margin so partial redraws never leave
// fringe pixels behind.
constexpr int STALK_REGION_X = STALK_LX - 8;
constexpr int STALK_REGION_Y = 30;
constexpr int STALK_REGION_W = (STALK_RX - STALK_LX) + 16;
constexpr int STALK_REGION_H = (STALK_BASE_Y - STALK_REGION_Y) + 4;

constexpr uint16_t COLOR_BG    = TFT_BLACK;
constexpr uint16_t COLOR_BODY  = color565(220, 195, 160);
constexpr uint16_t COLOR_SHADE = color565( 70,  55,  40);
constexpr uint16_t COLOR_DARK  = color565( 40,  30,  25);
constexpr uint16_t COLOR_EYE   = color565(255, 255, 255);
constexpr uint16_t COLOR_PUPIL = color565(  0,   0,   0);
constexpr uint16_t COLOR_SLIME = color565(110, 200, 255);
constexpr uint16_t COLOR_TEXT  = color565(225, 225, 225);
constexpr uint16_t COLOR_MOUTH = color565( 60,  20,  20);

// Triangle-wave LUTs so we don't pull in libm sin() at runtime. The
// shapes are mirrored sines, close enough for the eye.
constexpr int kPulseTri[12] = {0, 1, 2, 3, 2, 1, 0, 1, 2, 3, 2, 1};
constexpr int kSwayTri [12] = {0, 1, 2, 2, 1, 0, -1, -2, -2, -1, 0, 0};

inline int pulse_offset(uint32_t ms) {
  // 800 ms period, 12 steps.
  return kPulseTri[(ms / 67U) % 12U];
}

inline int sway_offset(uint32_t ms) {
  // 1.5 s period, 12 steps.
  return kSwayTri[(ms / 125U) % 12U];
}

void draw_caption(TFT_eSPI& tft, const char* name) {
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(COLOR_TEXT, COLOR_BG);
  tft.drawString(name, W / 2, 4, 2);
}

void draw_message(TFT_eSPI& tft, const std::string& msg) {
  tft.fillRect(0, 154, W, 16, COLOR_BG);
  if (msg.empty()) return;
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(COLOR_SLIME, COLOR_BG);
  tft.drawString(msg.c_str(), W / 2, 154, 2);
}

void draw_slime_trail(TFT_eSPI& tft) {
  for (int x = 16; x < W - 16; x += 8) {
    tft.fillCircle(x, 144, 1, COLOR_SLIME);
  }
}

void draw_body(TFT_eSPI& tft) {
  tft.fillEllipse(BODY_CX, BODY_CY, BODY_RX, BODY_RY, COLOR_BODY);
  // Bottom shadow band — gives the body a sense of weight against the
  // slime trail, two pixels of shading is enough.
  tft.drawFastHLine(BODY_CX - BODY_RX + 4, BODY_CY + BODY_RY - 1,
                    (BODY_RX - 4) * 2, COLOR_SHADE);
}

void draw_shell(TFT_eSPI& tft, uint16_t shell_color, int dr) {
  const int r = SHELL_R + dr;
  tft.fillCircle(SHELL_CX, SHELL_CY, r, shell_color);
  // Shell rim — darker outline so the colour reads against any bg.
  tft.drawCircle(SHELL_CX, SHELL_CY, r, COLOR_DARK);
  // Spiral: three nested circles offset towards the centre, dark shade.
  tft.drawCircle(SHELL_CX + 4, SHELL_CY + 2, r * 2 / 3, COLOR_SHADE);
  tft.drawCircle(SHELL_CX + 7, SHELL_CY + 4, r / 3,     COLOR_SHADE);
  tft.fillCircle(SHELL_CX + 9, SHELL_CY + 5, 3,         COLOR_DARK);
}

void draw_mouth(TFT_eSPI& tft, Mouth mouth) {
  const int mx = 105;
  const int my = 118;
  switch (mouth) {
    case Mouth::SMILE:
      // Small upturned arc: two pixels for cheekiness.
      tft.fillCircle(mx,     my + 2, 2, COLOR_MOUTH);
      tft.fillCircle(mx - 5, my,     2, COLOR_MOUTH);
      tft.fillCircle(mx + 5, my,     2, COLOR_MOUTH);
      break;
    case Mouth::FROWN:
      tft.fillCircle(mx,     my - 2, 2, COLOR_MOUTH);
      tft.fillCircle(mx - 5, my + 1, 2, COLOR_MOUTH);
      tft.fillCircle(mx + 5, my + 1, 2, COLOR_MOUTH);
      break;
    case Mouth::NEUTRAL:
      tft.fillRect(mx - 4, my, 9, 2, COLOR_MOUTH);
      break;
  }
}

void draw_eyestalks(TFT_eSPI& tft, int eyestalk_dy, int sway) {
  const int len = STALK_LEN_BASE - eyestalk_dy * 2;  // negative dy = raised = longer
  for (int x_base : {STALK_LX, STALK_RX}) {
    const int tip_x = x_base + (x_base == STALK_LX ? -sway : sway);
    const int tip_y = STALK_BASE_Y - len;
    // Stalk: 2-px-thick line for visibility.
    tft.drawLine(x_base,     STALK_BASE_Y, tip_x,     tip_y, COLOR_BODY);
    tft.drawLine(x_base + 1, STALK_BASE_Y, tip_x + 1, tip_y, COLOR_BODY);
    // Eye: white ball with pupil.
    tft.fillCircle(tip_x, tip_y, 4, COLOR_EYE);
    tft.fillCircle(tip_x, tip_y - 1, 1, COLOR_PUPIL);
  }
}

}  // namespace

void TftDisplay::setSprite(Sprite sprite) {
  if (sprite_ == sprite) return;
  sprite_ = sprite;
  dirty_ = true;
}

void TftDisplay::setMessage(std::string_view msg) {
  if (std::string_view(msg_) == msg) return;
  msg_.assign(msg.data(), msg.size());
  dirty_ = true;
}

void TftDisplay::tick(uint32_t ms_since_boot) {
  if (dirty_) {
    renderFull();
    dirty_ = false;
    last_tick_ms_ = ms_since_boot;
    return;
  }

  // Throttle animation redraws to ~30 fps so we don't beat on the SPI
  // bus (and so MV-2's heap stays flat).
  if (ms_since_boot - last_tick_ms_ < 33U) return;
  last_tick_ms_ = ms_since_boot;

  const SpriteStyle style = sprite_style(sprite_);

  // Eyestalk sway is universal but very small (±2 px) so it never feels
  // like the snail is twitching.
  const int sway = sway_offset(ms_since_boot);
  if (sway != last_eyestalk_dy_) {
    last_eyestalk_dy_ = sway;
    renderEyestalks(sway);
  }

  if (style.pulse) {
    const int dr = pulse_offset(ms_since_boot);
    if (dr != last_pulse_dr_) {
      last_pulse_dr_ = dr;
      renderShellPulse(dr);
    }
  } else if (last_pulse_dr_ != 0) {
    last_pulse_dr_ = 0;
    renderShellPulse(0);  // settle back when leaving an alert state
  }
}

void TftDisplay::renderFull() {
  const SpriteStyle style = sprite_style(sprite_);

  tft_.fillScreen(COLOR_BG);
  draw_caption(tft_, sprite_name(sprite_));
  draw_slime_trail(tft_);
  draw_body(tft_);
  draw_shell(tft_, style.shell_color, 0);
  draw_mouth(tft_, style.mouth);
  draw_eyestalks(tft_, style.eyestalk_dy, /*sway=*/0);
  draw_message(tft_, msg_);

  last_eyestalk_dy_ = 0;
  last_pulse_dr_    = 0;
}

void TftDisplay::renderEyestalks(int sway) {
  const SpriteStyle style = sprite_style(sprite_);
  // Erase + redraw the stalk band only. ~60×66 px, well under the SPI
  // bandwidth budget at 30 fps.
  tft_.fillRect(STALK_REGION_X, STALK_REGION_Y,
                STALK_REGION_W, STALK_REGION_H, COLOR_BG);
  draw_eyestalks(tft_, style.eyestalk_dy, sway);
}

void TftDisplay::renderShellPulse(int dr) {
  const SpriteStyle style = sprite_style(sprite_);
  // Erase the shell bounding box at the maximum pulse radius, then
  // redraw at the current radius.
  const int r_max = SHELL_R + 3 + 2;  // +2 margin for the rim
  tft_.fillRect(SHELL_CX - r_max, SHELL_CY - r_max,
                r_max * 2, r_max * 2, COLOR_BG);
  draw_shell(tft_, style.shell_color, dr);
}

}  // namespace buddy
