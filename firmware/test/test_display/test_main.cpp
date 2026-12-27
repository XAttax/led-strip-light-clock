#include <AmbientLight.h>
#include <BrightnessWish.h>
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

static float at(const Settings& settings, float reading) { return settings.shownBrightness({reading, false}); }

// What a phone does: says how bright, and nothing else.
static void wish(BrightnessWish& memory, Settings& settings, int percent, Room room, uint32_t now = 0) {
    Settings next = settings;
    next.brightness = percent;
    memory.settle(settings, next, true, room, now);
    settings = next;
}

static void automatic(BrightnessWish& memory, Settings& settings, bool on, Room room) {
    Settings next = settings;
    next.autoBrightness = on;
    memory.settle(settings, next, false, room, 0);
    settings = next;
}

static void brightness_follows_the_room() {
    Settings settings;
    TEST_ASSERT_FLOAT_WITHIN(0.01f, settings.room.dark, at(settings, 4095));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, settings.room.lit, at(settings, 2600));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, settings.room.bright, at(settings, 0));
    for (int reading = 0; reading < 4095; reading++) {  // without a jump, nor a step backwards
        const float step = at(settings, reading) - at(settings, reading + 1);
        TEST_ASSERT_TRUE(step >= 0 && step < 0.1f);
    }
    TEST_ASSERT_EQUAL_FLOAT(settings.room.night, settings.shownBrightness({4095, true}));
    settings.autoBrightness = false;
    TEST_ASSERT_EQUAL_FLOAT(settings.brightness, at(settings, 4095));
    TEST_ASSERT_EQUAL_FLOAT(settings.room.night, settings.shownBrightness({4095, true}));

    TEST_ASSERT_EQUAL_FLOAT(1, ledLevel(100, false));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.218f, ledLevel(50, false));
    TEST_ASSERT_TRUE(ledLevel(0, false) > 0 && ledLevel(0, true) > 0);  // dim, but never lost: there is an off switch
}

// Whatever the light, and whatever was there before, the wall shows the number that the user has just chosen.
static void a_wish_is_granted_at_once_in_any_light() {
    for (int start = 0; start <= 100; start += 20) {
        for (int reading = 0; reading <= 4095; reading += 13) {
            for (int percent = 0; percent <= 100; percent += 5) {
                BrightnessWish memory;
                Settings settings;
                settings.room = RoomBrightness::fromTaste(start);
                wish(memory, settings, percent, {static_cast<float>(reading), false});
                TEST_ASSERT_FLOAT_WITHIN(1.05f, percent, at(settings, reading));
                const RoomBrightness& room = settings.room;
                TEST_ASSERT_TRUE(0 <= room.dark && room.dark <= room.lit && room.lit <= room.bright && room.bright <= 100);
            }
        }
    }
}

static void each_kind_of_light_is_remembered() {
    BrightnessWish memory;
    Settings settings;
    wish(memory, settings, 45, {2600, false});
    wish(memory, settings, 12, {4095, false}, 10'000);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 45, at(settings, 2600));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 12, at(settings, 4095));

    settings.brightness = 33;
    wish(memory, settings, 7, {4095, true});  // at night, only the night changes
    TEST_ASSERT_EQUAL_FLOAT(7, settings.shownBrightness({4095, true}));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 12, at(settings, 4095));
    TEST_ASSERT_EQUAL(33, settings.brightness);
}

static void a_detour_leaves_no_trace() {
    BrightnessWish memory;
    Settings settings;
    const RoomBrightness before = settings.room;
    const Room dark{4095, false};
    for (int percent = 24; percent <= 100; percent++) wish(memory, settings, percent, dark, percent * 30);
    TEST_ASSERT_EQUAL_FLOAT(100, settings.room.lit);  // a lit room is never dimmer than a dark one
    for (int percent = 100; percent >= 10; percent--) wish(memory, settings, percent, dark, 20'000);
    TEST_ASSERT_EQUAL_FLOAT(10, settings.room.dark);
    TEST_ASSERT_EQUAL_FLOAT(before.lit, settings.room.lit);
    TEST_ASSERT_EQUAL_FLOAT(before.bright, settings.room.bright);

    wish(memory, settings, 80, dark, 30'000);
    wish(memory, settings, 30, dark, 200'000);  // much later: 80 was really wanted, in a lit room too
    TEST_ASSERT_EQUAL_FLOAT(80, settings.room.lit);
}

static void leaving_the_automatic_mode_changes_nothing_on_the_wall() {
    BrightnessWish memory;
    for (const int reading : {0, 1800, 2600, 3669, 4095}) {
        const Room room{static_cast<float>(reading), false};
        Settings settings;
        const float shown = at(settings, reading);
        automatic(memory, settings, false, room);
        TEST_ASSERT_FLOAT_WITHIN(0.5f, shown, at(settings, reading));
        TEST_ASSERT_EQUAL_FLOAT(at(settings, 0), at(settings, 4095));  // and nothing moves any more
        wish(memory, settings, 64, room);
        TEST_ASSERT_EQUAL_FLOAT(64, at(settings, reading));
        automatic(memory, settings, true, room);
        TEST_ASSERT_FLOAT_WITHIN(0.01f, shown, at(settings, reading));  // the taste is still there
    }
}

// The clock on the wall ran with 20 % until version 2.2: the update must not surprise anyone.
static void the_old_setting_is_carried_over() {
    const RoomBrightness room = RoomBrightness::fromTaste(20);
    const auto level = [&](float reading) { return ledLevel(room.at(reading), false) * 255; };
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 33.7f, level(2600));  // read on the clock, in the evening, lamps on
    TEST_ASSERT_FLOAT_WITHIN(0.8f, 5.7f, level(3885));   // one lamp off
    TEST_ASSERT_FLOAT_WITHIN(0.8f, 4.4f, level(4095));   // all of them
    TEST_ASSERT_FLOAT_WITHIN(2, 7.7f, level(3669));      // a dull afternoon
    TEST_ASSERT_FLOAT_WITHIN(0.02f, 0.52f, ledLevel(room.night, true) * 255);
    for (int taste = 0; taste <= 100; taste++) {
        const RoomBrightness any = RoomBrightness::fromTaste(taste);
        TEST_ASSERT_TRUE(0 < any.night && any.night < any.dark && any.dark < any.lit && any.lit <= any.bright && any.bright <= 100);
    }
}

static void phones_only_hear_about_real_changes() {
    LightWatch watch;
    TEST_ASSERT_TRUE(watch.changed(40, {2600, false}, 0));
    int changes = 0;
    for (int i = 0; i < 1000; i++) {
        changes += watch.changed(40 + (i % 2 ? 0.6f : -0.6f), {i % 2 ? 2560.0f : 2640.0f, false}, i * 100);
        changes += watch.changed(40.2f, {2600, false}, i * 100 + 50);
    }
    TEST_ASSERT_EQUAL(0, changes);
    TEST_ASSERT_TRUE(watch.changed(41, {2600, false}, 100'000));  // at once
    TEST_ASSERT_EQUAL_STRING("lit", watch.roomName());
    TEST_ASSERT_FALSE(watch.changed(41.6f, {2600, false}, 101'000));  // small, but there to stay: 42, not 41
    TEST_ASSERT_TRUE(watch.changed(41.6f, {2600, false}, 102'000));
    TEST_ASSERT_FALSE(watch.changed(41.6f, {2600, false}, 110'000));

    TEST_ASSERT_TRUE(watch.changed(41.6f, {3400, false}, 110'000));
    TEST_ASSERT_EQUAL_STRING("dark", watch.roomName());
    TEST_ASSERT_FALSE(watch.changed(41.6f, {3250, false}, 110'000));
    TEST_ASSERT_TRUE(watch.changed(41.6f, {3400, true}, 110'000));
    TEST_ASSERT_EQUAL_STRING("night", watch.roomName());
    TEST_ASSERT_TRUE(watch.changed(41.6f, {900, false}, 110'000));
    TEST_ASSERT_EQUAL_STRING("bright", watch.roomName());
}

static void a_brief_shadow_is_smoothed_out() {
    AmbientLight light = settledAt(1000);
    light.addSample(4095);
    TEST_ASSERT_TRUE(light.room().reading < 1300);
}

static void night_mode_does_not_flicker() {
    AmbientLight light = settledAt(3600);
    light.updateNight(true);
    TEST_ASSERT_TRUE(light.room().night);
    light = settledAt(3400);  // between the thresholds: a fresh start stays in day mode
    light.updateNight(true);
    TEST_ASSERT_FALSE(light.room().night);

    light = settledAt(3600);
    light.updateNight(true);
    for (int i = 0; i < 100; i++) light.addSample(3400);
    light.updateNight(true);
    TEST_ASSERT_TRUE(light.room().night);  // same reading, but the night has already begun
    for (int i = 0; i < 100; i++) light.addSample(3200);
    light.updateNight(true);
    TEST_ASSERT_FALSE(light.room().night);
}

static void night_mode_only_applies_during_its_hours() {
    AmbientLight light = settledAt(4000);
    light.updateNight(true);
    TEST_ASSERT_TRUE(light.room().night);
    light.updateNight(false);
    TEST_ASSERT_FALSE(light.room().night);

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
    RUN_TEST(a_wish_is_granted_at_once_in_any_light);
    RUN_TEST(each_kind_of_light_is_remembered);
    RUN_TEST(a_detour_leaves_no_trace);
    RUN_TEST(leaving_the_automatic_mode_changes_nothing_on_the_wall);
    RUN_TEST(the_old_setting_is_carried_over);
    RUN_TEST(phones_only_hear_about_real_changes);
    RUN_TEST(a_brief_shadow_is_smoothed_out);
    RUN_TEST(night_mode_does_not_flicker);
    RUN_TEST(night_mode_only_applies_during_its_hours);
    return UNITY_END();
}
