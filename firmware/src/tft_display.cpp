#include "tft_display.h"

#include <TFT_eSPI.h>

#include <cstdio>

namespace buddy {

namespace {

// Canvas (rotation 1 → landscape).
constexpr int W = 320;
constexpr int H = 170;

// Top strip reserved for the two Quota gauges (ADR-0003). 16 px total,
// 8 px per gauge row. Caption + snail shift down by the same amount so
// the message band at y=154 stays untouched.
constexpr int GAUGE_STRIP_H  = 16;
constexpr int GAUGE_ROW_H    = 8;
constexpr int GAUGE_ROW_Y[2] = {0, 8};

// Stale window matches ADR-0003: no fresh /quota POST in 10 minutes → dim
// the gauges. The statusline POSTs every few seconds while a Session is
// open, so 10 minutes ≈ "no Claude active for a while."
constexpr uint32_t GAUGE_STALE_MS = 10UL * 60UL * 1000UL;

// Threshold colours mirror ~/.claude/statusline.sh: green <70, yellow
// 70..89, red ≥90. Dim variants are darker for the stale state.
constexpr uint16_t COLOR_GAUGE_OK   = color565( 50, 200,  80);
constexpr uint16_t COLOR_GAUGE_WARN = color565(240, 220,  60);
constexpr uint16_t COLOR_GAUGE_CRIT = color565(255,  60,  60);
constexpr uint16_t COLOR_GAUGE_DIM  = color565( 80,  80,  80);
constexpr uint16_t COLOR_GAUGE_TXT  = color565(200, 200, 200);
constexpr uint16_t COLOR_GAUGE_TXT_DIM = color565(100, 100, 100);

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
// Snail shifts down by GAUGE_STRIP_H so the top strip can hold both
// gauges without overlapping the caption.
constexpr int FRAME_Y    = 30;
constexpr int CAPTION_Y  = GAUGE_STRIP_H + 0;  // y=16, between gauges and snail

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
  tft.fillRect(0, CAPTION_Y, W, 14, COLOR_BG);
  tft.setTextDatum(TC_DATUM);
  tft.setTextSize(1);
  tft.setTextColor(COLOR_TEXT, COLOR_BG);
  tft.drawString(name, W / 2, CAPTION_Y, 2);
}

uint16_t gauge_color_for(uint8_t pct, bool stale) {
  if (stale) return COLOR_GAUGE_DIM;
  if (pct >= 90) return COLOR_GAUGE_CRIT;
  if (pct >= 70) return COLOR_GAUGE_WARN;
  return COLOR_GAUGE_OK;
}

// Format `secs` as a short countdown matching ~/.claude/statusline.sh:
//   0 -> "now", <60 -> "<1m", <3600 -> "Nm",
//   <86400 -> "NhNm",  else -> "NdNh".
// Writes into `out` (size >= 8 bytes is plenty for any value up to u32_max).
void format_countdown(uint32_t secs, char* out, std::size_t cap) {
  if (secs == 0) {
    std::snprintf(out, cap, "now");
    return;
  }
  if (secs < 60) {
    std::snprintf(out, cap, "<1m");
    return;
  }
  if (secs < 3600) {
    std::snprintf(out, cap, "%lum", static_cast<unsigned long>(secs / 60));
    return;
  }
  if (secs < 86400) {
    const uint32_t h = secs / 3600;
    const uint32_t m = (secs % 3600) / 60;
    std::snprintf(out, cap, "%luh%lum",
                  static_cast<unsigned long>(h),
                  static_cast<unsigned long>(m));
    return;
  }
  const uint32_t d = secs / 86400;
  const uint32_t h = (secs % 86400) / 3600;
  std::snprintf(out, cap, "%lud%luh",
                static_cast<unsigned long>(d),
                static_cast<unsigned long>(h));
}

void draw_gauge_row(TFT_eSPI& tft, int y, const char* label,
                    const Gauge& g, uint32_t age_secs, bool stale) {
  // Clear the row first so re-renders never leave artefacts.
  tft.fillRect(0, y, W, GAUGE_ROW_H, COLOR_BG);

  // If this individual gauge has no data, just draw the label dimmed.
  const uint16_t label_color = (stale || !g.valid) ? COLOR_GAUGE_TXT_DIM : COLOR_GAUGE_TXT;
  tft.setTextDatum(TL_DATUM);
  tft.setTextSize(1);
  tft.setTextColor(label_color, COLOR_BG);
  tft.drawString(label, 2, y, 1);

  if (!g.valid) {
    return;
  }

  // Bar geometry. 100 px wide, 1 px per percent — easiest to read.
  constexpr int BAR_X = 18;
  constexpr int BAR_W = 100;
  constexpr int BAR_H = 6;
  const int bar_y = y + 1;

  const uint16_t fill_color = gauge_color_for(g.pct, stale);
  const uint16_t outline    = stale ? COLOR_GAUGE_DIM : COLOR_GAUGE_TXT_DIM;

  tft.drawRect(BAR_X, bar_y, BAR_W, BAR_H, outline);
  int fill = static_cast<int>(g.pct);
  if (fill > 100) fill = 100;
  if (fill > 0) {
    tft.fillRect(BAR_X + 1, bar_y + 1, fill - 1 > 0 ? fill - 1 : 1, BAR_H - 2, fill_color);
  }

  // Decrement the countdown locally — the Bridge wrote seconds-until-reset
  // at send time; subtract elapsed wall-time here.
  uint32_t secs_left = g.reset_secs;
  if (age_secs >= secs_left) {
    secs_left = 0;
  } else {
    secs_left -= age_secs;
  }

  char pct_buf[6];
  std::snprintf(pct_buf, sizeof(pct_buf), "%u%%", static_cast<unsigned>(g.pct));
  tft.setTextColor(label_color, COLOR_BG);
  tft.drawString(pct_buf, BAR_X + BAR_W + 6, y, 1);

  char count_buf[10];
  format_countdown(secs_left, count_buf, sizeof(count_buf));
  tft.drawString(count_buf, BAR_X + BAR_W + 6 + 30, y, 1);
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

void TftDisplay::setGauges(const GaugePayload& gauges) {
  if (!gauges.valid) return;
  gauges_           = gauges;
  has_gauges_       = true;
  gauges_set_at_ms_ = millis();
  gauges_dirty_     = true;
}

void TftDisplay::tick(uint32_t ms_since_boot) {
  if (dirty_) {
    renderFull();
    dirty_ = false;
    last_tick_ms_ = ms_since_boot;
    // renderFull paints the strip too, so the gauge clock restarts here.
    last_gauge_render_ms_ = ms_since_boot;
    gauges_dirty_ = false;
    return;
  }

  // Gauge countdown ticks at ~1 Hz; also re-renders immediately when a
  // fresh setGauges marked them dirty.
  if (has_gauges_ &&
      (gauges_dirty_ || ms_since_boot - last_gauge_render_ms_ >= 1000)) {
    renderGauges(ms_since_boot);
    last_gauge_render_ms_ = ms_since_boot;
    gauges_dirty_ = false;
  }

  if (ms_since_boot - last_tick_ms_ < FRAME_MS) return;
  last_tick_ms_ = ms_since_boot;

  const int frame = static_cast<int>((ms_since_boot / FRAME_MS) % FRAME_N);
  if (frame == last_frame_) return;
  renderFrame(frame);
}

void TftDisplay::renderFull() {
  tft_.fillScreen(COLOR_BG);
  if (has_gauges_) {
    renderGauges(millis());
  }
  draw_caption(tft_, sprite_name(sprite_));
  draw_frame(tft_, 0, sprite_style(sprite_).shell_color);
  draw_message(tft_, msg_);
  last_frame_ = 0;
}

void TftDisplay::renderFrame(int frame_idx) {
  draw_frame(tft_, frame_idx, sprite_style(sprite_).shell_color);
  last_frame_ = frame_idx;
}

void TftDisplay::renderGauges(uint32_t ms_since_boot) {
  const uint32_t elapsed_ms = ms_since_boot - gauges_set_at_ms_;
  const bool     stale      = elapsed_ms > GAUGE_STALE_MS;
  const uint32_t age_secs   = elapsed_ms / 1000;
  draw_gauge_row(tft_, GAUGE_ROW_Y[0], "5h", gauges_.five_hour, age_secs, stale);
  draw_gauge_row(tft_, GAUGE_ROW_Y[1], "7d", gauges_.weekly,    age_secs, stale);
}

}  // namespace buddy
