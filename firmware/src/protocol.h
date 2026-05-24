#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace buddy {

struct StatusPayload {
  uint8_t     code = 0;
  std::string msg;
  bool        valid = false;
};

// Decode a Status payload (Bridge -> Buddy).
// Layout: [state_code, ...UTF-8 message bytes]. Empty buffers are invalid.
StatusPayload parse_status(const uint8_t* data, std::size_t len);

// Quota gauge wire format (Bridge -> Buddy, Gauge characteristic). See
// ADR-0003 and bridge/src/.../gauge.py for the canonical definition.
//
//   [version=0x01, 5h_pct, 5h_reset_secs(u32 BE),
//                  wk_pct, wk_reset_secs(u32 BE)]      = 11 bytes
//
// `pct == 0xFF` is the "no data" sentinel for a single gauge — the rest
// of the payload may still carry the other gauge. `reset_secs` is a
// seconds-until-reset countdown computed by the Bridge at write time;
// the firmware decrements locally.

constexpr std::size_t kGaugeVersion    = 0x01;
constexpr std::size_t kGaugePayloadLen = 11;
constexpr uint8_t     kGaugeNoData     = 0xFF;

struct Gauge {
  uint8_t  pct         = 0;
  uint32_t reset_secs  = 0;
  bool     valid       = false;  // pct != 0xFF
};

struct GaugePayload {
  uint8_t version = 0;
  Gauge   five_hour;
  Gauge   weekly;
  bool    valid = false;
};

GaugePayload parse_gauge(const uint8_t* data, std::size_t len);

}  // namespace buddy
