#include "tft_display.h"

#include <TFT_eSPI.h>

namespace buddy {

namespace {

// Canvas (rotation 1 → landscape).
constexpr int W = 320;
constexpr int H = 170;

// Hand-drawn ASCII snail, 3 frames, 12×5 char cells. Sourced from the user;
// the original used `·` (U+00B7) for the eye dot and `´` (U+00B4) for the
// bottom-shell ornament — substituted to `.` and `'` so the on-chip GLCD
// font (ASCII only) covers everything. Eye `.` is disambiguated from shell
// `.` by position (see color_at).
constexpr int FRAME_W  = 12;
constexpr int FRAME_H  = 5;
constexpr int FRAME_N  = 3;
constexpr int FRAME_MS = 250;

const char* const kFrames[FRAME_N][FRAME_H] = {
    {
        "            ",
        " .    .--.  ",
        R"(  \  ( @ )  )",
        R"(   \_`--'   )",
        "  ~~~~~~~   ",
    },
    {
        "            ",
        "  .   .--.  ",
        "  |  ( @ )  ",
        R"(   \_`--'   )",
        "  ~~~~~~~   ",
    },
    {
        "            ",
        " .    .--.  ",
        R"(  \  ( @  ) )",
        R"(   \_`--'   )",
        "   ~~~~~~   ",
    },
};

// GLCD font is 6×8 px; setTextSize(3) scales to 18×24 px per cell. 12 cells
// wide → 216 px, centred at x=52. 5 rows × 24 → 120 px, anchored at y=26
// so the caption (y=4) and the message band (y=154) both have room.
constexpr int TEXT_SIZE  = 3;
constexpr int CHAR_W     = 6 * TEXT_SIZE;
constexpr int CHAR_H     = 8 * TEXT_SIZE;
constexpr int FRAME_PX_W = FRAME_W * CHAR_W;
constexpr int FRAME_PX_H = FRAME_H * CHAR_H;
constexpr int FRAME_X    = (W - FRAME_PX_W) / 2;
constexpr int FRAME_Y    = 26;

constexpr uint16_t COLOR_BG    = TFT_BLACK;
constexpr uint16_t COLOR_BODY  = color565(220, 195, 160);
constexpr uint16_t COLOR_DARK  = color565(  0,   0,   0);
constexpr uint16_t COLOR_EYE   = color565(255, 255, 255);
constexpr uint16_t COLOR_SLIME = color565(110, 200, 255);
constexpr uint16_t COLOR_TEXT  = color565(225, 225, 225);

// Map a single ASCII cell to a colour. shell_color carries the per-state
// cue (purple THINKING, green WORKING_BASH, …) and lights up everything
// the eye reads as "the shell": `.--.`, `( )`, `_`--'`. Body strokes
// (`\`, `|`, `_`) stay tan, the spiral (`@`) stays dark, the slime
// trail (`~`) stays blue, and the lone eye-dot at row 1 col < 4 is
// always white so the snail's gaze reads against any shell colour.
inline uint16_t color_at(int row, int col, char c, uint16_t shell_color) {
  if (c == '~') return COLOR_SLIME;
  if (c == '@') return COLOR_DARK;
  if (c == '.' && row == 1 && col < 4) return COLOR_EYE;
  if (c == '\\' || c == '|' || c == '_') return COLOR_BODY;
  return shell_color;
}

void draw_caption(TFT_eSPI& tft, const char* name) {
  tft.setTextDatum(TC_DATUM);
  tft.setTextSize(1);
  tft.setTextColor(COLOR_TEXT, COLOR_BG);
  tft.drawString(name, W / 2, 4, 2);
}

void draw_message(TFT_eSPI& tft, const std::string& msg) {
  tft.fillRect(0, 154, W, 16, COLOR_BG);
  if (msg.empty()) return;
  tft.setTextDatum(TC_DATUM);
  tft.setTextSize(1);
  tft.setTextColor(COLOR_SLIME, COLOR_BG);
  tft.drawString(msg.c_str(), W / 2, 154, 2);
}

void draw_frame(TFT_eSPI& tft, int frame_idx, uint16_t shell_color) {
  tft.fillRect(FRAME_X, FRAME_Y, FRAME_PX_W, FRAME_PX_H, COLOR_BG);
  tft.setTextSize(TEXT_SIZE);
  tft.setTextDatum(TL_DATUM);
  for (int row = 0; row < FRAME_H; ++row) {
    const char* line = kFrames[frame_idx][row];
    for (int col = 0; col < FRAME_W && line[col] != '\0'; ++col) {
      const char c = line[col];
      if (c == ' ') continue;
      tft.setTextColor(color_at(row, col, c, shell_color), COLOR_BG);
      tft.drawChar(static_cast<uint16_t>(c),
                   FRAME_X + col * CHAR_W,
                   FRAME_Y + row * CHAR_H);
    }
  }
  tft.setTextSize(1);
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

  if (ms_since_boot - last_tick_ms_ < FRAME_MS) return;
  last_tick_ms_ = ms_since_boot;

  const int frame = static_cast<int>((ms_since_boot / FRAME_MS) % FRAME_N);
  if (frame == last_frame_) return;
  renderFrame(frame);
}

void TftDisplay::renderFull() {
  tft_.fillScreen(COLOR_BG);
  draw_caption(tft_, sprite_name(sprite_));
  draw_frame(tft_, 0, sprite_style(sprite_).shell_color);
  draw_message(tft_, msg_);
  last_frame_ = 0;
}

void TftDisplay::renderFrame(int frame_idx) {
  draw_frame(tft_, frame_idx, sprite_style(sprite_).shell_color);
  last_frame_ = frame_idx;
}

}  // namespace buddy
