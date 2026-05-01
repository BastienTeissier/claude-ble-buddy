#pragma once

#include <string_view>

#include "sprite.h"

namespace buddy {

// Renderer abstraction. The real implementation drives the LCD; the test
// implementation records calls so pure-logic tests can assert what would
// have been drawn without linking any display library.
class IDisplay {
 public:
  virtual ~IDisplay() = default;
  virtual void setSprite(Sprite sprite) = 0;
  virtual void setMessage(std::string_view msg) = 0;
};

}  // namespace buddy
