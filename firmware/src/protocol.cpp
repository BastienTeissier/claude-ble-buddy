#include "protocol.h"

namespace buddy {

StatusPayload parse_status(const uint8_t* data, std::size_t len) {
  StatusPayload p;
  if (data == nullptr || len == 0) {
    return p;
  }
  p.code = data[0];
  if (len > 1) {
    p.msg.assign(reinterpret_cast<const char*>(data + 1), len - 1);
  }
  p.valid = true;
  return p;
}

namespace {

uint32_t read_u32_be(const uint8_t* p) {
  return (static_cast<uint32_t>(p[0]) << 24) |
         (static_cast<uint32_t>(p[1]) << 16) |
         (static_cast<uint32_t>(p[2]) << 8)  |
          static_cast<uint32_t>(p[3]);
}

Gauge decode_gauge(uint8_t pct, const uint8_t* reset_be) {
  Gauge g;
  g.pct        = pct;
  g.reset_secs = read_u32_be(reset_be);
  g.valid      = (pct != kGaugeNoData);
  return g;
}

}  // namespace

GaugePayload parse_gauge(const uint8_t* data, std::size_t len) {
  GaugePayload p;
  if (data == nullptr || len != kGaugePayloadLen) {
    return p;
  }
  if (data[0] != kGaugeVersion) {
    return p;
  }
  p.version   = data[0];
  p.five_hour = decode_gauge(data[1], data + 2);
  p.weekly    = decode_gauge(data[6], data + 7);
  p.valid     = true;
  return p;
}

}  // namespace buddy
