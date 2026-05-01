#include <unity.h>

#include "sprite.h"

using buddy::Sprite;
using buddy::sprite_for;
using buddy::sprite_name;

void test_known_codes_map_to_sprites() {
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::IDLE),         static_cast<int>(sprite_for(0x00)));
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::THINKING),     static_cast<int>(sprite_for(0x01)));
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::WORKING_BASH), static_cast<int>(sprite_for(0x02)));
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::WORKING_EDIT), static_cast<int>(sprite_for(0x03)));
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::WAITING),      static_cast<int>(sprite_for(0x04)));
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::HAPPY),        static_cast<int>(sprite_for(0x05)));
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::WORRIED),      static_cast<int>(sprite_for(0x06)));
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::ALERT),        static_cast<int>(sprite_for(0x07)));
}

// Unknown codes must NOT silently fall through to IDLE — that masks bugs
// where the bridge sends a code the firmware doesn't yet handle.
void test_unknown_code_is_unknown() {
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::UNKNOWN), static_cast<int>(sprite_for(0x42)));
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::UNKNOWN), static_cast<int>(sprite_for(0x7F)));
  TEST_ASSERT_EQUAL(static_cast<int>(Sprite::UNKNOWN), static_cast<int>(sprite_for(0x80)));
}

void test_sprite_names() {
  TEST_ASSERT_EQUAL_STRING("IDLE",     sprite_name(Sprite::IDLE));
  TEST_ASSERT_EQUAL_STRING("ALERT",    sprite_name(Sprite::ALERT));
  TEST_ASSERT_EQUAL_STRING("UNKNOWN",  sprite_name(Sprite::UNKNOWN));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_known_codes_map_to_sprites);
  RUN_TEST(test_unknown_code_is_unknown);
  RUN_TEST(test_sprite_names);
  return UNITY_END();
}
