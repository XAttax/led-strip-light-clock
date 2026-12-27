#include <Glyphs.h>
#include <Output.h>
#include <Renderer.h>
#include <unity.h>

#include <algorithm>
#include <cmath>
#include <memory>

using namespace geometry;

void setUp() {}
void tearDown() {}

namespace {

constexpr Output::BoxOrder kInOrder{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13};

struct Bench {
    Renderer renderer;
    Moment moment;
    Frame frame;
    Output output;

    Bench() { moment.boxesMapped = true; }
    void show(int minuteOfDay, int frames = 1, uint32_t step = 16) {
        moment.minuteOfDay = minuteOfDay;
        for (int i = 0; i < frames; i++) {
            moment.ms += step;
            moment.second = moment.ms / 1000.0f;
            renderer.render(moment, frame);
        }
        output.encode(frame, kInOrder);
    }
    void settle(int minuteOfDay) { show(minuteOfDay, 40, 200); }
};

float brightest(const Rgb& c) { return std::max({c.r, c.g, c.b}); }

Settings withScene(const Scene& scene) {
    Settings s;
    s.scene = scene;
    return s;
}

Scene plain(uint32_t color) {
    Scene s;
    s.digits.colors[0] = s.boxes.colors[0] = rgb8(color);
    return s;
}

}  // namespace

static void the_strip_runs_through_each_digit_in_one_stroke() {
    for (int i = 1; i < kDigitLeds; i++) {
        const Point a = digitLed(i - 1), b = digitLed(i);
        const float jump = std::hypot(a.x - b.x, a.y - b.y);
        // Next LED of the same segment, corner between two segments, or the wire to the next digit.
        TEST_ASSERT_TRUE_MESSAGE(jump < 0.12f || (i % 9 == 0 && jump < 1.2f), "the strip jumps");
    }
    TEST_ASSERT_TRUE(digitLed(0).x == 7);                // the first LED is on the far right
    TEST_ASSERT_TRUE(digitLed(kDigitLeds - 1).x == 0);  // and the last one on the far left
}

static void classic_gives_the_same_light_as_firmware_1() {
    Bench bench;
    bench.moment.level = 100 / 255.0f;
    bench.settle(12 * 60 + 34);
    const auto channel = [&](int segment, int c) {  // GRB. The diffuser blends the 9 LEDs
        float sum = 0;
        for (int i = 0; i < 9; i++) sum += bench.output.digits[(segment * 9 + i) * 3 + c];
        return sum / 9;
    };
    const auto expected = [](int v) { return v * 100 / 255.0f; };
    const int minutes = 0, hours = 3 * 7;  // segment b of "4", then of "1"
    TEST_ASSERT_FLOAT_WITHIN(0.5f, expected(0x21), channel(minutes, 1));
    TEST_ASSERT_FLOAT_WITHIN(0.5f, expected(0x96), channel(minutes, 0));
    TEST_ASSERT_FLOAT_WITHIN(0.5f, expected(0xf3), channel(minutes, 2));
    TEST_ASSERT_FLOAT_WITHIN(0.5f, expected(0xe0), channel(hours, 1));
    TEST_ASSERT_FLOAT_WITHIN(0.5f, expected(0x29), channel(hours, 0));
    TEST_ASSERT_FLOAT_WITHIN(0.5f, expected(0x14), channel(hours, 2));
    TEST_ASSERT_FLOAT_WITHIN(1.1f, 0x89 * 150 / 255.0f, bench.output.boxes[0]);
    TEST_ASSERT_FLOAT_WITHIN(1.1f, 0xc5 * 150 / 255.0f, bench.output.boxes[2]);
    TEST_ASSERT_EQUAL(0, bench.output.boxes[1]);
}

static void only_the_segments_of_the_time_are_lit() {
    for (const Scene& scene : scenes::builtIn()) {
        Bench bench;
        bench.renderer.apply(withScene(scene));
        bench.moment.level = 0.5f;
        for (int minute : {0, 8 * 60 + 8, 12 * 60 + 34, 17 * 60 + 56, 23 * 60 + 59}) {
            bench.settle(minute);
            const int values[4] = {minute % 10, minute % 60 / 10, minute / 60 % 10, minute / 600};
            for (int i = 0; i < kDigitLeds; i++) {
                const bool lit = glyphs::digit(values[i / 63]) >> (i / 9 % 7) & 1;
                TEST_ASSERT_TRUE_MESSAGE(lit == (brightest(bench.frame.digits[i]) > 0), scene.id);
            }
        }
    }
}

static void digits_stay_readable_in_every_scene() {
    for (const Scene& scene : scenes::builtIn()) {
        Bench bench;
        bench.renderer.apply(withScene(scene));
        bench.settle(8 * 60 + 8);
        for (int second = 0; second < 300; second++) {
            bench.show(8 * 60 + 8, 4, 250);
            float darkest = 1, top = 0;
            for (int s = 0; s < 28; s++) {  // the eye sees segments, not single LEDs
                float light = 0;
                for (int i = 0; i < 9; i++) light += brightest(bench.frame.digits[s * 9 + i]) / 9;
                if (light == 0) continue;
                darkest = std::min(darkest, light);
                top = std::max(top, light);
            }
            TEST_ASSERT_TRUE_MESSAGE(darkest > 0.15f, scene.id);
            TEST_ASSERT_TRUE_MESSAGE(top / darkest < 5, scene.id);
        }
    }
}

static void the_wiring_never_carries_more_than_4_amps() {
    Bench bench;
    Settings settings = withScene(plain(0xffffff));
    settings.transition = Transition::None;
    bench.renderer.apply(settings);
    bench.moment.level = 1;
    bench.settle(0);
    float most = 0, least = 100;
    for (int minute = 0; minute < 24 * 60; minute++) {
        bench.show(minute);
        most = std::max(most, bench.output.digitAmps);
        least = std::min(least, bench.output.digitAmps);
        TEST_ASSERT_TRUE(bench.output.limited);
    }
    TEST_ASSERT_TRUE(most <= Output::kMaxDigitAmps);
    TEST_ASSERT_TRUE(least > 3.5f);  // and the limiter does not waste brightness either
    bench.moment.notice = {Notice::Code, 8888, 1};
    bench.show(0);
    TEST_ASSERT_TRUE(bench.output.digitAmps <= Output::kMaxDigitAmps);
    bench.moment.notice = {};
    bench.moment.level = 0.1f;
    bench.settle(8 * 60 + 8);
    TEST_ASSERT_FALSE(bench.output.limited);
}

static void night_is_dim_warm_and_keeps_its_shades() {
    Bench bench;
    bench.moment.level = 1.2f / 255;
    bench.moment.night = true;
    bench.settle(8);
    int red = 0, green = 0, blue = 0;
    for (int i = 0; i < 9; i++) {
        green += bench.output.digits[i * 3];
        red += bench.output.digits[i * 3 + 1];
        blue += bench.output.digits[i * 3 + 2];
    }
    TEST_ASSERT_INT_WITHIN(2, 11, red);   // 1.2 on average over 9 LEDs: impossible with a single LED
    TEST_ASSERT_INT_WITHIN(1, 4, green);
    TEST_ASSERT_INT_WITHIN(1, 0, blue);
    for (uint8_t v : bench.output.boxes) TEST_ASSERT_EQUAL(0, v);
}

static void boxes_keep_their_own_light_whatever_the_scene() {
    Bench bench;
    Settings settings = withScene(*scenes::findBuiltIn("ocean"));
    settings.boxLight.own.count = kBoxes;
    for (int i = 0; i < kBoxes; i++) settings.boxLight.own.colors[i] = rgb8(i % 2 ? 0xffffff : 0x200000 * (i / 2 + 1));
    bench.renderer.apply(settings);
    bench.settle(600);
    const auto before = bench.frame.boxes;
    TEST_ASSERT_TRUE(before[1].r > 0.99f && before[1].b > 0.99f);
    TEST_ASSERT_TRUE(before[0].r > 0 && before[0].g == 0);
    const auto expectSame = [&] {
        for (int i = 0; i < kBoxes; i++) {
            TEST_ASSERT_FLOAT_WITHIN(0.001f, before[i].r, bench.frame.boxes[i].r);
            TEST_ASSERT_FLOAT_WITHIN(0.001f, before[i].g, bench.frame.boxes[i].g);
            TEST_ASSERT_FLOAT_WITHIN(0.001f, before[i].b, bench.frame.boxes[i].b);
        }
    };
    settings.scene = *scenes::findBuiltIn("embers");
    bench.renderer.apply(settings);
    for (int i = 0; i < 100; i++) {  // the digits change scene, then the minute changes: no flicker on the objects
        bench.show(i < 50 ? 600 : 601);
        expectSame();
    }

    settings.boxLight.followScene = true;
    bench.renderer.apply(settings);
    bench.settle(601);
    TEST_ASSERT_TRUE(bench.frame.boxes[1].b < 0.2f);  // embers: no more white
}

static void the_colon_only_makes_the_objects_breathe() {
    Bench bench;
    Settings settings;
    settings.colon = Colon::Pulse;
    settings.boxLight.own.colors[0] = rgb8(0xffffff);
    bench.renderer.apply(settings);
    float low = 9, high = 0;
    for (int i = 0; i < 100; i++) {
        bench.show(600, 1, 40);
        TEST_ASSERT_EQUAL_FLOAT(bench.frame.boxes[3].r, bench.frame.boxes[3].b);  // still white
        TEST_ASSERT_EQUAL_FLOAT(1, bench.frame.boxes[2].r);
        low = std::min(low, bench.frame.boxes[3].r);
        high = std::max(high, bench.frame.boxes[3].r);
    }
    TEST_ASSERT_TRUE(high > 0.98f && low > 0.5f && low < 0.6f);
}

static void the_colon_beats_in_the_middle_boxes_only_when_they_are_known() {
    Bench bench;
    Settings settings;
    settings.boxLight.followScene = true;
    settings.colon = Colon::Pulse;
    bench.renderer.apply(settings);
    float low = 9, high = 0;
    for (int i = 0; i < 100; i++) {
        bench.show(600, 1, 40);
        const float top = bench.frame.boxes[3].r, bottom = bench.frame.boxes[10].r;
        TEST_ASSERT_EQUAL_FLOAT(top, bottom);
        low = std::min(low, top);
        high = std::max(high, top);
    }
    TEST_ASSERT_TRUE(high > 0.95f && low < 0.35f);
    TEST_ASSERT_EQUAL_FLOAT(0, bench.frame.boxes[2].r);  // its neighbours keep the scene

    bench.moment.boxesMapped = false;
    bench.show(600);
    TEST_ASSERT_EQUAL_FLOAT(0, bench.frame.boxes[3].r);
}

static void box_leds_follow_the_calibration() {
    Bench bench;
    bench.show(600);
    Output::BoxOrder reversed;
    for (int i = 0; i < kBoxes; i++) reversed[i] = kBoxes - 1 - i;
    for (int i = 0; i < kBoxes; i++) bench.frame.boxes[i] = {i / 13.0f, 0, 0};
    bench.frame.boxLevel = 1;
    bench.output.encode(bench.frame, reversed);
    TEST_ASSERT_EQUAL(255, bench.output.boxes[0 * 3 + 1]);
    TEST_ASSERT_EQUAL(0, bench.output.boxes[13 * 3 + 1]);

    bench.moment.notice = {Notice::Calibration, 5, 0};
    bench.show(600);
    for (int led = 0; led < kBoxes; led++) TEST_ASSERT_EQUAL(led == 5, bench.output.boxes[led * 3] > 0);
}

static void changes_are_gradual() {
    for (Transition transition : {Transition::Fade, Transition::Wipe}) {
        Bench bench;
        Settings settings = withScene(plain(0xffffff));
        settings.transition = transition;
        bench.renderer.apply(settings);
        bench.settle(8);
        auto previous = std::make_unique<Frame>(bench.frame);
        for (int i = 0; i < 80; i++) {  // 08 -> 09, segment e of the last digit goes out
            bench.show(9);
            for (int led = 0; led < kDigitLeds; led++) {
                TEST_ASSERT_TRUE(std::fabs(bench.frame.digits[led].r - previous->digits[led].r) < 0.12f);
            }
            *previous = bench.frame;
        }
        TEST_ASSERT_EQUAL_FLOAT(0, bench.frame.digits[6 * 9 + 4].r);

        settings.scene = plain(0x000000);
        settings.scene.digits.colors[0] = rgb8(0xff0000);
        bench.renderer.apply(settings);
        bench.show(9);
        TEST_ASSERT_TRUE(bench.frame.digits[0].g > 0.9f);
        bench.show(9, 30);
        TEST_ASSERT_TRUE(bench.frame.digits[0].g < 0.001f);

        settings.on = false;
        bench.renderer.apply(settings);
        bench.show(9);
        TEST_ASSERT_TRUE(bench.frame.digitLevel > 0);
        bench.show(9, 50);
        TEST_ASSERT_EQUAL_FLOAT(0, bench.frame.digitLevel);
        TEST_ASSERT_EQUAL_FLOAT(0, bench.frame.boxLevel);
        bench.moment.notice = {Notice::Code, 1234, 1};  // the pairing code shows up even then
        bench.show(9);
        TEST_ASSERT_TRUE(bench.frame.digitLevel > 0.1f);
    }
}

static void waiting_for_the_time_is_never_black_nor_a_false_time() {
    Bench bench;
    bench.show(-1);
    for (int i = 0; i < 300; i++) {
        bench.show(-1);
        for (int led = 0; led < kDigitLeds; led++) {
            TEST_ASSERT_TRUE((led / 9 % 7 == 3) == (brightest(bench.frame.digits[led]) > 0));  // dashes
        }
    }
}

// Months of uptime must not make the animations jerky.
static void animations_stay_smooth_for_months() {
    for (const Scene& scene : scenes::builtIn()) {
        Painter painter;
        painter.setLayer(scene.digits);
        for (int i = 0; i < 100; i++) painter.advance(86400);
        Rgb last = painter.at({3, 1}, 1, 4, 100);
        float total = 0;
        for (int i = 0; i < 600; i++) {
            painter.advance(0.016f);
            const Rgb color = painter.at({3, 1}, 1, 4, 100);
            const float step = std::fabs(color.r - last.r) + std::fabs(color.g - last.g) + std::fabs(color.b - last.b);
            TEST_ASSERT_TRUE_MESSAGE(step < 0.15f, scene.id);
            total += step;
            last = color;
        }
        if (scene.digits.effect != Effect::Paint) TEST_ASSERT_TRUE_MESSAGE(total > 0.01f, scene.id);
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(the_strip_runs_through_each_digit_in_one_stroke);
    RUN_TEST(classic_gives_the_same_light_as_firmware_1);
    RUN_TEST(only_the_segments_of_the_time_are_lit);
    RUN_TEST(digits_stay_readable_in_every_scene);
    RUN_TEST(the_wiring_never_carries_more_than_4_amps);
    RUN_TEST(night_is_dim_warm_and_keeps_its_shades);
    RUN_TEST(boxes_keep_their_own_light_whatever_the_scene);
    RUN_TEST(the_colon_only_makes_the_objects_breathe);
    RUN_TEST(the_colon_beats_in_the_middle_boxes_only_when_they_are_known);
    RUN_TEST(box_leds_follow_the_calibration);
    RUN_TEST(changes_are_gradual);
    RUN_TEST(waiting_for_the_time_is_never_black_nor_a_false_time);
    RUN_TEST(animations_stay_smooth_for_months);
    return UNITY_END();
}
