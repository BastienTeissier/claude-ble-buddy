#include <unity.h>

#include <cstdint>

#include "protocol.h"

using buddy::GaugePayload;
using buddy::parse_gauge;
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

void test_gauge_well_formed_both_gauges() {
  const uint8_t buf[] = {
      0x01,
      70, 0x00, 0x00, 0x0E, 0x10,  // 5h: 70%, 3600 s
      35, 0x00, 0x09, 0x3A, 0x80,  // weekly: 35%, 604800 s
  };
  auto p = parse_gauge(buf, sizeof(buf));
  TEST_ASSERT_TRUE(p.valid);
  TEST_ASSERT_EQUAL_UINT8(0x01, p.version);
  TEST_ASSERT_TRUE(p.five_hour.valid);
  TEST_ASSERT_EQUAL_UINT8(70, p.five_hour.pct);
  TEST_ASSERT_EQUAL_UINT32(3600u, p.five_hour.reset_secs);
  TEST_ASSERT_TRUE(p.weekly.valid);
  TEST_ASSERT_EQUAL_UINT8(35, p.weekly.pct);
  TEST_ASSERT_EQUAL_UINT32(604800u, p.weekly.reset_secs);
}

void test_gauge_no_data_sentinel_marks_invalid_per_gauge() {
  const uint8_t buf[] = {
      0x01,
      0xFF, 0, 0, 0, 0,
      35, 0, 0, 0, 60,
  };
  auto p = parse_gauge(buf, sizeof(buf));
  TEST_ASSERT_TRUE(p.valid);
  TEST_ASSERT_FALSE(p.five_hour.valid);
  TEST_ASSERT_TRUE(p.weekly.valid);
  TEST_ASSERT_EQUAL_UINT8(35, p.weekly.pct);
  TEST_ASSERT_EQUAL_UINT32(60u, p.weekly.reset_secs);
}

void test_gauge_wrong_length_invalid() {
  const uint8_t buf[] = {0x01, 70, 0, 0, 0, 60};  // 6 bytes, not 11
  auto p = parse_gauge(buf, sizeof(buf));
  TEST_ASSERT_FALSE(p.valid);
}

void test_gauge_unknown_version_invalid() {
  const uint8_t buf[] = {
      0x02,  // future version we don't speak
      70, 0, 0, 0x0E, 0x10,
      35, 0, 0x09, 0x3A, 0x80,
  };
  auto p = parse_gauge(buf, sizeof(buf));
  TEST_ASSERT_FALSE(p.valid);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_empty_buffer_is_invalid);
  RUN_TEST(test_zero_length_with_pointer_is_invalid);
  RUN_TEST(test_single_byte_is_code_only);
  RUN_TEST(test_code_plus_message);
  RUN_TEST(test_non_ascii_bytes_preserved);
  RUN_TEST(test_gauge_well_formed_both_gauges);
  RUN_TEST(test_gauge_no_data_sentinel_marks_invalid_per_gauge);
  RUN_TEST(test_gauge_wrong_length_invalid);
  RUN_TEST(test_gauge_unknown_version_invalid);
  return UNITY_END();
}
