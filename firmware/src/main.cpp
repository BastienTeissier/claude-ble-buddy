#include <TFT_eSPI.h>

#include "ble.h"
#include "logger.h"

TFT_eSPI tft;

void setup() {
  Serial.begin(115200);
  delay(100);

  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);

  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("Hello World", 160, 85, 4);

  ble_init();
  LOG_DBG("heap_free=%u", ESP.getFreeHeap());
}

void loop() {
  ble_loop();
  delay(10);
}
