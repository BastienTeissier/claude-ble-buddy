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

}  // namespace buddy
