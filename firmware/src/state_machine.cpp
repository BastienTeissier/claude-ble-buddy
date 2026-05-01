#include "state_machine.h"

namespace buddy {

bool StateMachine::apply(const StatusPayload& payload) {
  if (!payload.valid) {
    return false;
  }
  const bool changed =
      payload.code != current_code_ || payload.msg != current_msg_;
  current_code_ = payload.code;
  current_msg_  = payload.msg;
  return changed;
}

RenderIntent StateMachine::intent() const {
  return RenderIntent{sprite_for(current_code_), current_msg_};
}

}  // namespace buddy
