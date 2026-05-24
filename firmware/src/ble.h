#pragma once

#include <Arduino.h>

#include "display.h"
#include "state_machine.h"

// BLE GATT layout for the Claude Buddy.
//
// Service UUID:    4b5adf6f-73dd-4c7b-b76c-52cc07a20001
//   Status char:   ...0002  WRITE_NR  (Bridge -> Buddy)  — state code + message
//   Event char:    ...0003  NOTIFY    (Buddy  -> Bridge) — tap event
//   Gauge char:    ...0004  WRITE_NR  (Bridge -> Buddy)  — quota gauges (ADR-0003)
//
// Status payload (binary):
//   byte 0   : state code (uint8). See STATE_* below.
//              0x00-0x7F = activity layer (v1 uses 0x00-0x07)
//              0x80-0xFF = reserved for v2 alert overlay layer (ADR-0001)
//   bytes 1+ : optional UTF-8 message, no null terminator.
//
// Event payload (binary):
//   byte 0 : event code (uint8). See EVENT_* below.
//
// Gauge payload (binary, 11 bytes, see protocol.h / ADR-0003):
//   byte 0    : version (0x01)
//   byte 1    : 5h percentage (0..100, or 0xFF = no data)
//   bytes 2-5 : 5h reset countdown in seconds (uint32 big-endian)
//   byte 6    : weekly percentage (0..100, or 0xFF = no data)
//   bytes 7-10: weekly reset countdown in seconds (uint32 big-endian)

#define BLE_DEVICE_NAME "ClaudeBuddy"

#define BLE_SERVICE_UUID     "4b5adf6f-73dd-4c7b-b76c-52cc07a20001"
#define BLE_STATUS_CHAR_UUID "4b5adf6f-73dd-4c7b-b76c-52cc07a20002"
#define BLE_EVENT_CHAR_UUID  "4b5adf6f-73dd-4c7b-b76c-52cc07a20003"
#define BLE_GAUGE_CHAR_UUID  "4b5adf6f-73dd-4c7b-b76c-52cc07a20004"

// Activity-layer state codes (v1).
constexpr uint8_t STATE_IDLE         = 0x00;
constexpr uint8_t STATE_THINKING     = 0x01;
constexpr uint8_t STATE_WORKING_BASH = 0x02;
constexpr uint8_t STATE_WORKING_EDIT = 0x03;
constexpr uint8_t STATE_WAITING      = 0x04;
constexpr uint8_t STATE_HAPPY        = 0x05;
constexpr uint8_t STATE_WORRIED      = 0x06;
constexpr uint8_t STATE_ALERT        = 0x07;

// Event codes (Buddy -> Bridge).
constexpr uint8_t EVENT_TAP_SINGLE = 0x01;
constexpr uint8_t EVENT_TAP_LONG   = 0x02;  // reserved, not emitted in v1
constexpr uint8_t EVENT_TAP_DOUBLE = 0x03;  // reserved, not emitted in v1
// 0x10-0x1F reserved for Button B (second board button) — v2 only.

// Bind the BLE layer to a state machine + display so status writes update
// the on-screen render. Must be called before ble_init().
void ble_bind(buddy::StateMachine* sm, buddy::IDisplay* display);

void ble_init();
void ble_loop();
void ble_send_event(uint8_t event_code);
