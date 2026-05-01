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

}  // namespace buddy
