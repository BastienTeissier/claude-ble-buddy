#include <unity.h>

#include <cstdint>

#include "protocol.h"

using buddy::parse_status;

void test_empty_buffer_is_invalid() {
  auto p = parse_status(nullptr, 0);
  TEST_ASSERT_FALSE(p.valid);
}

void test_zero_length_with_pointer_is_invalid() {
  const uint8_t buf[] = {0x07};
  auto p = parse_status(buf, 0);
  TEST_ASSERT_FALSE(p.valid);
}

void test_single_byte_is_code_only() {
  const uint8_t buf[] = {0x03};
  auto p = parse_status(buf, sizeof(buf));
  TEST_ASSERT_TRUE(p.valid);
  TEST_ASSERT_EQUAL_UINT8(0x03, p.code);
  TEST_ASSERT_TRUE(p.msg.empty());
}

void test_code_plus_message() {
  const uint8_t buf[] = {0x03, 'h', 'i'};
  auto p = parse_status(buf, sizeof(buf));
  TEST_ASSERT_TRUE(p.valid);
  TEST_ASSERT_EQUAL_UINT8(0x03, p.code);
  TEST_ASSERT_EQUAL_STRING("hi", p.msg.c_str());
}

void test_non_ascii_bytes_preserved() {
  const uint8_t buf[] = {0x07, 0xC3, 0xA9};  // "é" in UTF-8
  auto p = parse_status(buf, sizeof(buf));
  TEST_ASSERT_TRUE(p.valid);
  TEST_ASSERT_EQUAL_size_t(2, p.msg.size());
  TEST_ASSERT_EQUAL_UINT8(0xC3, static_cast<uint8_t>(p.msg[0]));
  TEST_ASSERT_EQUAL_UINT8(0xA9, static_cast<uint8_t>(p.msg[1]));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_empty_buffer_is_invalid);
  RUN_TEST(test_zero_length_with_pointer_is_invalid);
  RUN_TEST(test_single_byte_is_code_only);
  RUN_TEST(test_code_plus_message);
  RUN_TEST(test_non_ascii_bytes_preserved);
  return UNITY_END();
}
