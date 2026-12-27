#include <AmbientLight.h>
#include <Glyphs.h>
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
    TEST_ASSERT_FLOAT_WITHIN(1, 149.7f, settledAt(0).targetBrightness());
    TEST_ASSERT_FLOAT_WITHIN(1, 77.5f, settledAt(2048).targetBrightness());
    TEST_ASSERT_FLOAT_WITHIN(1, 5.3f, settledAt(4095).targetBrightness());
    // Reading and brightness reported by the real clock on 2026-12-26.
    TEST_ASSERT_FLOAT_WITHIN(1, 16, settledAt(2880).targetBrightness());
}

static void a_brief_shadow_is_smoothed_out() {
    AmbientLight light = settledAt(1000);
    light.addSample(4095);
    TEST_ASSERT_TRUE(light.reading() < 1300);
}

static void night_mode_does_not_flicker() {
    AmbientLight light = settledAt(3600);
    light.updateNight(2);
    TEST_ASSERT_TRUE(light.night());
    light = settledAt(3400);  // between the thresholds: a fresh start stays in day mode
    light.updateNight(2);
    TEST_ASSERT_FALSE(light.night());

    light = settledAt(3600);
    light.updateNight(2);
    for (int i = 0; i < 100; i++) light.addSample(3400);
    light.updateNight(2);
    TEST_ASSERT_TRUE(light.night());  // same reading, but the night has already begun
    for (int i = 0; i < 100; i++) light.addSample(3200);
    light.updateNight(2);
    TEST_ASSERT_FALSE(light.night());
}

static void night_mode_only_applies_before_eight() {
    AmbientLight light = settledAt(4000);
    light.updateNight(23);
    TEST_ASSERT_FALSE(light.night());
    light.updateNight(0);
    TEST_ASSERT_TRUE(light.night());
    light.updateNight(8);
    TEST_ASSERT_FALSE(light.night());
    light.updateNight(-1);
    TEST_ASSERT_FALSE(light.night());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(digits_match_the_original_firmware);
    RUN_TEST(brightness_follows_the_room);
    RUN_TEST(a_brief_shadow_is_smoothed_out);
    RUN_TEST(night_mode_does_not_flicker);
    RUN_TEST(night_mode_only_applies_before_eight);
    return UNITY_END();
}
