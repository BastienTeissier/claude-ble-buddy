#include "button.h"

#include "ble.h"
#include "logger.h"

namespace {

// Mechanical bounce on the BOOT button is well under 10 ms in practice;
// 30 ms gives plenty of margin without making single presses feel
// laggy. Long-press / double-press codes (EVENT_TAP_LONG / DOUBLE) are
// reserved in ble.h but intentionally not emitted in v1 — MV-5 asserts
// they don't spam.
constexpr uint32_t DEBOUNCE_MS = 30;

int      g_last_stable_level = HIGH;
int      g_last_raw_level    = HIGH;
uint32_t g_last_change_ms    = 0;

}  // namespace

void button_init() {
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  g_last_stable_level = digitalRead(BUTTON_PIN);
  g_last_raw_level    = g_last_stable_level;
  g_last_change_ms    = millis();
}

void button_loop() {
  const int      raw = digitalRead(BUTTON_PIN);
  const uint32_t now = millis();

  if (raw != g_last_raw_level) {
    g_last_raw_level = raw;
    g_last_change_ms = now;
    return;  // wait for the level to settle
  }

  if (raw == g_last_stable_level) return;
  if (now - g_last_change_ms < DEBOUNCE_MS) return;

  g_last_stable_level = raw;

  // Active-low (INPUT_PULLUP, button to GND): falling edge = press.
  if (raw == LOW) {
    LOG_BLE("evt=tap_send code=0x%02X", EVENT_TAP_SINGLE);
    ble_send_event(EVENT_TAP_SINGLE);
  }
}
