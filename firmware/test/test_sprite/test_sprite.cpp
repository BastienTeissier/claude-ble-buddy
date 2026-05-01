#include <unity.h>

#include <set>

#include "sprite.h"

using buddy::color565;
using buddy::Mouth;
using buddy::Sprite;
using buddy::SpriteStyle;
using buddy::sprite_for;
using buddy::sprite_name;
using buddy::sprite_style;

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

// MV-1 distinguishability invariant: every Sprite must have a unique shell
// colour, otherwise two states will look identical at arm's length.
void test_every_sprite_has_unique_shell_color() {
  const Sprite all[] = {
      Sprite::IDLE, Sprite::THINKING, Sprite::WORKING_BASH,
      Sprite::WORKING_EDIT, Sprite::WAITING, Sprite::HAPPY,
      Sprite::WORRIED, Sprite::ALERT, Sprite::UNKNOWN,
  };
  std::set<uint16_t> seen;
  for (Sprite s : all) {
    const uint16_t c = sprite_style(s).shell_color;
    TEST_ASSERT_FALSE_MESSAGE(seen.count(c),
                              "duplicate shell colour breaks MV-1");
    seen.insert(c);
  }
}

// The eyestalk-pose convention is "negative dy = raised". ALERT is the
// most demanding state so it must have the lowest (most-raised) value;
// WORRIED is the most despondent so it must have the highest (drooped).
void test_alert_eyestalks_most_raised_worried_most_drooped() {
  const SpriteStyle alert   = sprite_style(Sprite::ALERT);
  const SpriteStyle worried = sprite_style(Sprite::WORRIED);
  const SpriteStyle idle    = sprite_style(Sprite::IDLE);

  TEST_ASSERT_LESS_THAN_INT(idle.eyestalk_dy,    alert.eyestalk_dy);
  TEST_ASSERT_GREATER_THAN_INT(idle.eyestalk_dy, worried.eyestalk_dy);
}

void test_alert_class_states_pulse() {
  TEST_ASSERT_TRUE(sprite_style(Sprite::ALERT).pulse);
  TEST_ASSERT_TRUE(sprite_style(Sprite::WAITING).pulse);
  TEST_ASSERT_FALSE(sprite_style(Sprite::IDLE).pulse);
  TEST_ASSERT_FALSE(sprite_style(Sprite::WORKING_BASH).pulse);
}

void test_mouth_shapes_match_emotional_class() {
  TEST_ASSERT_EQUAL(static_cast<int>(Mouth::SMILE),
                    static_cast<int>(sprite_style(Sprite::HAPPY).mouth));
  TEST_ASSERT_EQUAL(static_cast<int>(Mouth::FROWN),
                    static_cast<int>(sprite_style(Sprite::WORRIED).mouth));
  TEST_ASSERT_EQUAL(static_cast<int>(Mouth::FROWN),
                    static_cast<int>(sprite_style(Sprite::ALERT).mouth));
  TEST_ASSERT_EQUAL(static_cast<int>(Mouth::NEUTRAL),
                    static_cast<int>(sprite_style(Sprite::IDLE).mouth));
}

void test_color565_packs_correctly() {
  // Pure red -> 0xF800, pure green -> 0x07E0, pure blue -> 0x001F.
  TEST_ASSERT_EQUAL_HEX16(0xF800, color565(255,   0,   0));
  TEST_ASSERT_EQUAL_HEX16(0x07E0, color565(  0, 255,   0));
  TEST_ASSERT_EQUAL_HEX16(0x001F, color565(  0,   0, 255));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_known_codes_map_to_sprites);
  RUN_TEST(test_unknown_code_is_unknown);
  RUN_TEST(test_sprite_names);
  RUN_TEST(test_every_sprite_has_unique_shell_color);
  RUN_TEST(test_alert_eyestalks_most_raised_worried_most_drooped);
  RUN_TEST(test_alert_class_states_pulse);
  RUN_TEST(test_mouth_shapes_match_emotional_class);
  RUN_TEST(test_color565_packs_correctly);
  return UNITY_END();
}
