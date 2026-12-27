#include <AmbientLight.h>
#include <Glyphs.h>
#include <Settings.h>
#include <unity.h>

#include <vector>

void setUp() {}
void tearDown() {}

// The segments lit by the v1 firmware (ClockLight::displayDigit), known to look right on the wall.
static void digits_match_the_original_firmware() {
    const std::vector<std::vector<int>> original = {
        {0, 1, 2, 4, 5, 6}, {0, 4}, {0, 1, 3, 5, 6}, {0, 1, 3, 4, 5}, {0, 2, 3, 4},
        {1, 2, 3, 4, 5}, {1, 2, 3, 4, 5, 6}, {0, 1, 4}, {0, 1, 2, 3, 4, 5, 6}, {0, 1, 2, 3, 4, 5},
    };
    for (uint8_t d = 0; d < 10; d++) {
        uint8_t mask = 0;
        for (int segment : original[d]) mask |= 1 << segment;
        TEST_ASSERT_EQUAL_HEX8(mask, glyphs::digit(d));
    }
    TEST_ASSERT_EQUAL(glyphs::kBlank, glyphs::digit(10));
}

static AmbientLight settledAt(uint16_t raw) {
    AmbientLight light;
    light.addSample(raw);
    return light;
}

static void brightness_follows_the_room() {
    TEST_ASSERT_FLOAT_WITHIN(1, 149.5f, settledAt(0).level(50) * 255);
    TEST_ASSERT_FLOAT_WITHIN(1, 77.5f, settledAt(2600).level(50) * 255);
    TEST_ASSERT_FLOAT_WITHIN(1, 10, settledAt(4095).level(50) * 255);
    // The living room on a December day: 9 and 6/255 with firmware 1.x, found a bit dark.
    TEST_ASSERT_FLOAT_WITHIN(1, 33, settledAt(3250).level(50) * 255);
    TEST_ASSERT_FLOAT_WITHIN(1, 13.5f, settledAt(3870).level(50) * 255);
}

static void the_user_can_shift_the_automatic_brightness() {
    const AmbientLight light = settledAt(3250);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 4, light.level(100) / light.level(50));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.25f, light.level(0) / light.level(50));
    TEST_ASSERT_TRUE(settledAt(0).level(100) <= 1);
    TEST_ASSERT_EQUAL_FLOAT(1, AmbientLight::fixedLevel(100));
    TEST_ASSERT_TRUE(AmbientLight::fixedLevel(0) > 0);  // dim, but never lost: there is an off switch
}

static void a_brief_shadow_is_smoothed_out() {
    AmbientLight light = settledAt(1000);
    light.addSample(4095);
    TEST_ASSERT_TRUE(light.reading() < 1300);
}

static void night_mode_does_not_flicker() {
    AmbientLight light = settledAt(3600);
    light.updateNight(true);
    TEST_ASSERT_TRUE(light.night());
    light = settledAt(3400);  // between the thresholds: a fresh start stays in day mode
    light.updateNight(true);
    TEST_ASSERT_FALSE(light.night());

    light = settledAt(3600);
    light.updateNight(true);
    for (int i = 0; i < 100; i++) light.addSample(3400);
    light.updateNight(true);
    TEST_ASSERT_TRUE(light.night());  // same reading, but the night has already begun
    for (int i = 0; i < 100; i++) light.addSample(3200);
    light.updateNight(true);
    TEST_ASSERT_FALSE(light.night());
}

static void night_mode_only_applies_during_its_hours() {
    AmbientLight light = settledAt(4000);
    light.updateNight(true);
    TEST_ASSERT_TRUE(light.night());
    TEST_ASSERT_TRUE(light.level(50) * 255 < 1.5f);
    light.updateNight(false);
    TEST_ASSERT_FALSE(light.night());

    Night night;  // by default, from midnight to 8:00, like firmware 1.x
    TEST_ASSERT_TRUE(night.includes(0));
    TEST_ASSERT_TRUE(night.includes(7 * 60 + 59));
    TEST_ASSERT_FALSE(night.includes(8 * 60));
    TEST_ASSERT_FALSE(night.includes(23 * 60));
    TEST_ASSERT_FALSE(night.includes(-1));  // the time is not known yet
    night.from = 22 * 60 + 30;  // across midnight
    TEST_ASSERT_TRUE(night.includes(23 * 60));
    TEST_ASSERT_TRUE(night.includes(3 * 60));
    TEST_ASSERT_FALSE(night.includes(12 * 60));
    night.enabled = false;
    TEST_ASSERT_FALSE(night.includes(23 * 60));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(digits_match_the_original_firmware);
    RUN_TEST(brightness_follows_the_room);
    RUN_TEST(the_user_can_shift_the_automatic_brightness);
    RUN_TEST(a_brief_shadow_is_smoothed_out);
    RUN_TEST(night_mode_does_not_flicker);
    RUN_TEST(night_mode_only_applies_during_its_hours);
    return UNITY_END();
}
