#pragma once

#include <Arduino.h>

// On-board user button. The Binghe ESP32-S3-1.9 (and every ESP32-S3
// devkit) has a BOOT button on GPIO0 wired to GND. We read it as
// INPUT_PULLUP and call ble_send_event(EVENT_TAP_SINGLE) on a clean
// falling edge.
//
// Override BUTTON_PIN at compile time if a future board moves it.
#ifndef BUTTON_PIN
#define BUTTON_PIN 0
#endif

void button_init();
void button_loop();
