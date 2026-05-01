#pragma once

#include <Arduino.h>

// Structured single-line serial logging. Every line is parseable:
//   [t=<millis>] <KIND> key=value ...
// Kinds:
//   EVT — state-machine transitions (consumed by integration tests)
//   BLE — radio/connection events
//   DBG — diagnostic / heap / timing
// Keep messages on one line and quote any free-form text.

#define LOG_EVT(state_code, msg)                                              \
  do {                                                                        \
    Serial.printf("[t=%lu] EVT state=0x%02X msg=\"%s\"\n",                    \
                  static_cast<unsigned long>(millis()),                       \
                  static_cast<unsigned>(state_code), (msg));                  \
  } while (0)

#define LOG_BLE(fmt, ...)                                                     \
  do {                                                                        \
    Serial.printf("[t=%lu] BLE " fmt "\n",                                    \
                  static_cast<unsigned long>(millis()), ##__VA_ARGS__);       \
  } while (0)

#define LOG_DBG(fmt, ...)                                                     \
  do {                                                                        \
    Serial.printf("[t=%lu] DBG " fmt "\n",                                    \
                  static_cast<unsigned long>(millis()), ##__VA_ARGS__);       \
  } while (0)
