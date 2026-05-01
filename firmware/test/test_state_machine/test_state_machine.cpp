#include <unity.h>

#include "protocol.h"
#include "state_machine.h"

using buddy::Sprite;
using buddy::StateMachine;
using buddy::StatusPayload;

namespace {
StatusPayload make(uint8_t code, const char* msg) {
  StatusPayload p;
  p.valid = true;
  p.code = code;
  p.msg = msg;
  return p;
}
}  // namespace

void test_initial_intent_is_idle() {
  StateMachine sm;
  auto i = sm.intent();
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::IDLE), static_cast<int>(i.sprite));
  TEST_ASSERT_TRUE(i.message.empty());
}

void test_apply_invalid_payload_returns_false() {
  StateMachine sm;
  StatusPayload p;  // valid=false
  TEST_ASSERT_FALSE(sm.apply(p));
}

void test_apply_changes_intent() {
  StateMachine sm;
  TEST_ASSERT_TRUE(sm.apply(make(0x02, "npm test")));
  auto i = sm.intent();
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::WORKING_BASH), static_cast<int>(i.sprite));
  TEST_ASSERT_EQUAL_STRING("npm test", i.message.c_str());
}

void test_repeated_apply_with_same_payload_returns_false() {
  StateMachine sm;
  sm.apply(make(0x05, "ok"));
  TEST_ASSERT_FALSE(sm.apply(make(0x05, "ok")));
}

void test_message_only_change_counts_as_change() {
  StateMachine sm;
  sm.apply(make(0x02, "npm test"));
  TEST_ASSERT_TRUE(sm.apply(make(0x02, "pytest")));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_initial_intent_is_idle);
  RUN_TEST(test_apply_invalid_payload_returns_false);
  RUN_TEST(test_apply_changes_intent);
  RUN_TEST(test_repeated_apply_with_same_payload_returns_false);
  RUN_TEST(test_message_only_change_counts_as_change);
  return UNITY_END();
}
