#pragma once

#include <cstdint>
#include <string_view>

#include "protocol.h"
#include "sprite.h"

namespace buddy {

// Renderer abstraction. The real implementation drives the LCD; the test
// implementation records calls so pure-logic tests can assert what would
// have been drawn without linking any display library.
//
// `tick(ms_since_boot)` advances time-based animations (eyestalk sway,
// alert pulse). Default no-op so non-rendering implementations don't have
// to care.
//
// `setGauges` receives the latest parsed Gauge payload (ADR-0003). Default
// no-op so implementations that don't care about gauges (tests, future
// minimal renderers) don't have to override it.
class IDisplay {
 public:
  virtual ~IDisplay() = default;
  virtual void setSprite(Sprite sprite) = 0;
  virtual void setMessage(std::string_view msg) = 0;
  virtual void setGauges(const GaugePayload& /*gauges*/) {}
  virtual void tick(uint32_t /*ms_since_boot*/) {}
};

}  // namespace buddy
