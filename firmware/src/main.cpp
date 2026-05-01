#include <TFT_eSPI.h>

#include "ble.h"
#include "button.h"
#include "logger.h"
#include "state_machine.h"
#include "tft_display.h"

namespace {
TFT_eSPI            g_tft;
buddy::StateMachine g_sm;
buddy::TftDisplay   g_display(g_tft);
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(100);

  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);

  g_tft.init();
  g_tft.setRotation(1);
  g_display.setSprite(buddy::Sprite::IDLE);

  ble_bind(&g_sm, &g_display);
  ble_init();
  button_init();
  LOG_DBG("heap_free=%u", ESP.getFreeHeap());
}

void loop() {
  ble_loop();
  button_loop();
  g_display.tick(millis());
  delay(10);
}
