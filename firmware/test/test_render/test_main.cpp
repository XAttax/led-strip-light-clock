#include <Glyphs.h>
#include <Output.h>
#include <Renderer.h>
#include <unity.h>

#include <set>
#include <vector>

#include <string>

#include <algorithm>
#include <cmath>
#include <cstring>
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

static void the_effects_of_the_boxes_can_be_seen() {
    const Rgb color = toLinear(rgb8(0xff9a3c));
    for (int cell = 0; cell < kBoxes; cell++) {
        for (const CaseEffect effect : {CaseEffect::Candle, CaseEffect::Water, CaseEffect::Storm, CaseEffect::Rainbow}) {
            float least = 9, most = 0, sum = 0, jump = 0, hues[3] = {};
            Rgb last = cases::at(effect, color, cell, 0);
            for (uint32_t ms = 0; ms < 120'000; ms += 16) {
                const Rgb c = cases::at(effect, color, cell, ms);
                TEST_ASSERT_TRUE(c.r >= 0 && c.g >= 0 && c.b >= 0 && brightest(c) <= 1);
                least = std::min(least, brightest(c));
                most = std::max(most, brightest(c));
                sum += brightest(c) / (120'000 / 16);
                jump = std::max({jump, std::fabs(c.r - last.r), std::fabs(c.g - last.g), std::fabs(c.b - last.b)});
                hues[0] = std::max(hues[0], c.r), hues[1] = std::max(hues[1], c.g), hues[2] = std::max(hues[2], c.b);
                last = c;
            }
            const char* name = caseEffectName(effect);
            if (effect == CaseEffect::Rainbow) {
                TEST_ASSERT_TRUE_MESSAGE(least > 0.99f && hues[0] > 0.99f && hues[1] > 0.99f && hues[2] > 0.99f, name);
            } else {  // twice as bright for the eye is 4.6 times more light
                TEST_ASSERT_TRUE_MESSAGE(most > least * 4, name);
            }
            if (effect == CaseEffect::Candle || effect == CaseEffect::Water) TEST_ASSERT_TRUE_MESSAGE(sum > 0.3f, name);
            if (effect != CaseEffect::Storm) TEST_ASSERT_TRUE_MESSAGE(jump < 0.3f, name);
            const Rgb off = cases::at(effect, {}, cell, 1234);
            TEST_ASSERT_EQUAL_FLOAT(0, brightest(off));  // black is off, whatever the effect
        }
    }
}

// Beyond 3 flashes per second, some people can have a seizure.
static void lightning_is_harmless() {
    std::vector<uint32_t> flashes;
    float last = 1, before = 1;  // whatever is there at first is not a flash
    for (uint32_t ms = 0; ms < 40 * 60'000; ms += 10) {
        float light = 0;
        for (int cell = 0; cell < kBoxes; cell++) light = std::max(light, brightest(cases::at(CaseEffect::Storm, {0.2f, 0.3f, 1}, cell, ms)));
        if (light > last + 0.1f && last <= before + 0.1f) flashes.push_back(ms);
        before = last;
        last = light;
    }
    TEST_ASSERT_TRUE(flashes.size() > 500);
    for (size_t i = 3; i < flashes.size(); i++) TEST_ASSERT_TRUE(flashes[i] - flashes[i - 3] >= 1000);
}

static void the_museum_shows_each_box_in_turn() {
    Bench bench;
    Settings settings;
    settings.boxLight.own.count = kBoxes;
    for (int i = 0; i < kBoxes; i++) settings.boxLight.own.colors[i] = rgb8(i == 4 || i == 9 ? 0 : 0xffffff);  // two are off
    settings.boxLight.spotlight = 5;
    bench.renderer.apply(settings);
    std::vector<int> turns;
    for (int i = 0; i < 24 * 50; i++) {
        bench.show(600, 1, 100);
        int full = 0, shaded = 0, which = -1;
        for (int cell = 0; cell < kBoxes; cell++) {
            const float light = bench.frame.boxes[cell].r;
            if (light > 0.999f) full++, which = cell;
            if (cell != 4 && cell != 9 && light < cases::kInTheShade + 0.001f) shaded++;
        }
        if (full != 1 || shaded != 11) continue;  // from one to the next
        if (turns.empty() || turns.back() != which) turns.push_back(which);
    }
    TEST_ASSERT_INT_WITHIN(1, 24, turns.size());
    for (size_t i = 0; i + 12 <= turns.size(); i++) {
        TEST_ASSERT_EQUAL(12, std::set<int>(turns.begin() + i, turns.begin() + i + 12).size());
    }
    for (int count = 0; count <= kBoxes; count++) {  // whatever the number of boxes that are not off
        cases::Cells on{};
        for (int i = 0; i < count; i++) on[kBoxes - 1 - i] = true;
        std::set<int> seen;
        for (int i = 0; i < count; i++) seen.insert(cases::spotlit(on, 3000, i * 3000));
        TEST_ASSERT_EQUAL(count, seen.size());
        TEST_ASSERT_EQUAL(count ? kBoxes - 1 - 0 : -1, count ? *seen.rbegin() : cases::spotlit(on, 3000, 0));
    }

    const auto lit = [&] {
        return std::count_if(bench.frame.boxes.begin(), bench.frame.boxes.end(), [](const Rgb& c) { return c.r > 0.999f; });
    };
    settings.boxLight.own.colors[0] = rgb8(0xff0000);  // the user must see what they are changing, wherever it is
    bench.renderer.apply(settings);
    bench.show(600, 40);
    TEST_ASSERT_EQUAL(12, lit());
    bench.show(600, 400);
    TEST_ASSERT_TRUE(lit() <= 1);

    settings.boxLight.spotlight = 0;
    bench.renderer.apply(settings);
    bench.settle(600);
    for (int cell = 0; cell < kBoxes; cell++) TEST_ASSERT_EQUAL_FLOAT(cell == 4 || cell == 9 ? 0 : 1, bench.frame.boxes[cell].r);
}

static void a_wave_goes_through_the_boxes_on_the_hour() {
    Bench bench;
    Settings settings;
    settings.boxLight.own.colors[0] = rgb8(0x0000ff);
    bench.renderer.apply(settings);
    const auto still = [&] {
        for (const Rgb& c : bench.frame.boxes) {
            if (c.r > 0.002f || c.b < 0.998f) return false;
        }
        return true;
    };
    // How long the boxes move, and the ones that the crest reaches.
    const auto watch = [&](int minute) {
        std::vector<int> crests;
        int frames = 0;
        for (int i = 0; i < 500; i++) {
            bench.show(minute);
            frames += !still();
            for (int column = 0; column < kColumns; column++) {
                if (bench.frame.boxes[column].r > 0.45f && (crests.empty() || crests.back() != column)) crests.push_back(column);
            }
        }
        TEST_ASSERT_TRUE(still());
        return std::make_pair(frames * 16, crests);
    };
    TEST_ASSERT_EQUAL(0, watch(600).first);  // the time has just been set: nothing to announce
    TEST_ASSERT_EQUAL(0, watch(601).first);
    TEST_ASSERT_EQUAL(0, watch(659).first);
    const auto [ms, crests] = watch(660);
    TEST_ASSERT_INT_WITHIN(500, 4500, ms);
    const std::vector<int> thereAndBack{0, 1, 2, 3, 4, 5, 6, 5, 4, 3, 2, 1, 0};
    TEST_ASSERT_TRUE(crests == thereAndBack);
    watch(23 * 60 + 59);
    TEST_ASSERT_TRUE(watch(0).first > 0);  // midnight counts

    settings.boxLight.wave = false;
    bench.renderer.apply(settings);
    watch(119);
    TEST_ASSERT_EQUAL(0, watch(120).first);
    settings.boxLight.wave = true;
    bench.renderer.apply(settings);
    TEST_ASSERT_TRUE(watch(120).first > 0);  // chosen in the app: shown at once

    bench.moment.night = true;  // the boxes are off: they stay off
    bench.settle(179);
    for (int i = 0; i < 300; i++) {
        bench.show(180);
        for (uint8_t v : bench.output.boxes) TEST_ASSERT_EQUAL(0, v);
    }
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

constexpr Transition kAnimated[] = {Transition::Fade,  Transition::Wipe,    Transition::Morph, Transition::Roll,
                                    Transition::Comet, Transition::Sparkle, Transition::Neon};

static void transitions_go_from_one_shape_to_the_other() {
    for (Transition transition : kAnimated) {
        for (int before = 0; before <= 10; before++) {  // 10: blank
            for (int after = 0; after <= 10; after++) {
                const uint8_t from = glyphs::digit(before), to = glyphs::digit(after);
                float moved = 0;
                for (int led = 0; led < 63; led++) {
                    const bool was = from >> (led / 9) & 1, is = to >> (led / 9) & 1;
                    auto last = transitions::at(transition, from, to, led, 0.001f, before);
                    TEST_ASSERT_FLOAT_WITHIN(0.13f, was, last.amount);
                    for (float t = 0; t <= 1; t += 0.01f) {
                        const auto light = transitions::at(transition, from, to, led, t, before);
                        TEST_ASSERT_TRUE(light.amount >= 0 && light.amount <= 1 && light.spark >= 0 && light.spark <= 1);
                        moved = std::max(moved, std::fabs(light.amount - last.amount));
                        last = light;
                    }
                    last = transitions::at(transition, from, to, led, 0.999f, before);
                    TEST_ASSERT_FLOAT_WITHIN(0.05f, is, last.amount);  // no jump at the end
                    TEST_ASSERT_FLOAT_WITHIN(0.05f, 0, last.spark);
                }
                if (from == to) TEST_ASSERT_EQUAL_FLOAT(0, moved);
            }
        }
    }
}

static void surprise_plays_everything_but_never_twice_in_a_row() {
    Transition last = Transition::Surprise;
    int seen = 0;
    for (uint32_t i = 0; i < 300; i++) {
        const Transition next = transitions::pick(i * 2654435761u >> 16, last);
        TEST_ASSERT_TRUE(next != last && next > Transition::Fade && next < Transition::Surprise);
        seen |= 1 << static_cast<int>(next);
        last = next;
    }
    TEST_ASSERT_EQUAL(0b11111100, seen);
}

static void every_transition_ends_with_the_right_time() {
    for (int i = 0; i <= static_cast<int>(Transition::Surprise); i++) {
        Bench bench;
        Settings settings;
        settings.transition = static_cast<Transition>(i);
        bench.renderer.apply(settings);
        bench.settle(9 * 60 + 59);
        bench.show(10 * 60, 110);  // 1.76 s: the four digits, one after the other
        for (int led = 0; led < kDigitLeds; led++) {
            const int values[4] = {0, 0, 0, 1};
            const bool lit = glyphs::digit(values[led / 63]) >> (led / 9 % 7) & 1;
            TEST_ASSERT_TRUE(lit == (brightest(bench.frame.digits[led]) > 0));
        }
    }
}

static void choosing_a_transition_plays_it_at_once() {
    Bench bench;
    bench.settle(600);
    Settings settings;
    settings.transition = Transition::Roll;
    bench.renderer.apply(settings);
    const auto still = bench.frame.digits;
    const auto moved = [&] {
        float most = 0;
        for (int i = 0; i < kDigitLeds; i++) most = std::max(most, std::fabs(bench.frame.digits[i].r - still[i].r));
        return most;
    };
    bench.show(600, 25);
    TEST_ASSERT_TRUE(moved() > 0.3f);
    bench.show(600, 60);
    TEST_ASSERT_EQUAL_FLOAT(0, moved());
    bench.show(600, 200);
    TEST_ASSERT_EQUAL_FLOAT(0, moved());
}

static void a_transition_does_not_come_back_after_49_days() {
    Bench bench;
    bench.settle(600);
    bench.show(601, 100);
    const auto still = bench.frame.digits;
    for (uint32_t days = 1; days <= 60; days++) {
        bench.moment.ms += 24 * 3600 * 1000;
        bench.show(601);
        TEST_ASSERT_EQUAL_MEMORY(still.data(), bench.frame.digits.data(), sizeof still);
    }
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
    }

    Bench bench;
    Settings settings = withScene(plain(0xffffff));
    std::strcpy(settings.scene.id, "white");
    bench.renderer.apply(settings);
    bench.settle(8);
    settings.scene = plain(0xff0000);
    std::strcpy(settings.scene.id, "red");
    bench.renderer.apply(settings);
    bench.show(8);
    TEST_ASSERT_TRUE(bench.frame.digits[0].g > 0.9f);
    bench.show(8, 30);
    TEST_ASSERT_TRUE(bench.frame.digits[0].g < 0.001f);

    settings.on = false;
    bench.renderer.apply(settings);
    bench.show(8);
    TEST_ASSERT_TRUE(bench.frame.digitLevel > 0);
    bench.show(8, 50);
    TEST_ASSERT_EQUAL_FLOAT(0, bench.frame.digitLevel);
    TEST_ASSERT_EQUAL_FLOAT(0, bench.frame.boxLevel);
    bench.moment.notice = {Notice::Code, 1234, 1};  // the pairing code shows up even then
    bench.show(8);
    TEST_ASSERT_TRUE(bench.frame.digitLevel > 0.1f);
}

// A finger on the palette sends a colour every 33 ms: the wall must not trail behind.
static void colours_keep_up_with_a_finger() {
    Bench bench;
    Settings settings = withScene(plain(0x000000));
    bench.renderer.apply(settings);
    bench.settle(8);
    for (int i = 1; i <= 30; i++) {
        settings.scene = plain(0x010000 * (i * 8));
        settings.boxLight.own.colors[0] = rgb8(0x000001 * (i * 8));
        bench.renderer.apply(settings);
        bench.show(8, 2);
    }
    bench.show(8, 5);  // 80 ms later
    TEST_ASSERT_FLOAT_WITHIN(0.001f, toLinear(rgb8(0xf00000)).r, bench.frame.digits[0].r);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, toLinear(rgb8(0xf00000)).r, bench.frame.boxes[0].b);
}

static std::string shown(const Bench& bench) {  // what can be read on the wall, 4 digits
    std::string text;
    for (int d = kDigits - 1; d >= 0; d--) {
        uint8_t shape = 0;
        for (int s = 0; s < kSegments; s++) shape |= (brightest(bench.frame.digits[(d * 7 + s) * 9 + 4]) > 0) << s;
        char figure = shape == glyphs::kBlank ? ' ' : '?';
        for (int v = 0; v < 10; v++) if (glyphs::digit(v) == shape) figure = '0' + v;
        text += figure;
    }
    return text;
}

static void a_countdown_takes_the_place_of_the_time() {
    using State = Countdown::State;
    Bench bench;
    bench.settle(12 * 60 + 34);
    TEST_ASSERT_EQUAL_STRING("1234", shown(bench).c_str());
    const auto expect = [&](const char* text, State state, uint32_t leftMs) {
        bench.moment.timer = {state, 0, leftMs};
        bench.show(12 * 60 + 34, 60);
        TEST_ASSERT_EQUAL_STRING(text, shown(bench).c_str());
    };
    expect(" 500", State::Running, 300'000);
    expect(" 500", State::Running, 299'001);
    expect(" 459", State::Running, 299'000);
    expect(" 100", State::Running, 60'000);
    expect("  59", State::Running, 59'000);
    expect("  10", State::Running, 10'000);
    expect("   9", State::Running, 9'000);
    expect("   1", State::Running, 1);
    expect("1005", State::Running, 605'000);
    expect("9959", State::Running, 5'999'000);
    expect(" 140", State::Running, 6'000'000);  // from 100 minutes on, hours and minutes
    expect("2359", State::Running, 23 * 3'600'000 + 59 * 60'000);
    expect(" 130", State::Paused, 90'000);
    expect("0000", State::Done, 0);
    expect("1234", State::Idle, 0);

    bench.moment.timer = {State::Running, 0, 90'000};
    bench.show(-1, 60);  // even before the network has given the time
    TEST_ASSERT_EQUAL_STRING(" 130", shown(bench).c_str());
    bench.moment.notice = {Notice::Code, 4321, 1};
    bench.show(600, 60);
    TEST_ASSERT_EQUAL_STRING("4321", shown(bench).c_str());
    bench.moment.notice = {};
    bench.moment.timer = {};
    bench.show(5, 60);
    TEST_ASSERT_EQUAL_STRING("0005", shown(bench).c_str());  // the time keeps its zeros
}

static void a_countdown_wakes_the_digits_of_a_clock_that_is_off() {
    Bench bench;
    Settings settings;
    settings.on = false;
    bench.renderer.apply(settings);
    bench.settle(600);
    TEST_ASSERT_EQUAL_FLOAT(0, bench.frame.digitLevel);
    bench.moment.timer = {Countdown::State::Running, 0, 90'000};
    bench.show(600, 60);
    TEST_ASSERT_TRUE(bench.frame.digitLevel > 0.05f);
    TEST_ASSERT_EQUAL_FLOAT(0, bench.frame.boxLevel);
    bench.moment.timer = {};
    bench.show(600, 60);
    TEST_ASSERT_EQUAL_FLOAT(0, bench.frame.digitLevel);
}

static void the_end_of_a_countdown_can_be_seen_at_night() {
    Bench bench;
    bench.moment.night = true;
    bench.moment.level = 1.2f / 255;
    bench.settle(120);
    const auto boxes = bench.frame.boxes;
    bench.moment.timer = {Countdown::State::Done, 0, 0};
    float low = 9, high = 0;
    for (int i = 0; i < 200; i++) {
        bench.show(120);
        if (i < 100) continue;
        const float light = brightest(bench.frame.digits[4]) * bench.frame.digitLevel;
        low = std::min(low, light);
        high = std::max(high, light);
        TEST_ASSERT_EQUAL_MEMORY(boxes.data(), bench.frame.boxes.data(), sizeof boxes);  // the objects stay alone
    }
    TEST_ASSERT_TRUE(high > 0.1f && low < high * 0.2f);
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
    RUN_TEST(the_effects_of_the_boxes_can_be_seen);
    RUN_TEST(lightning_is_harmless);
    RUN_TEST(the_museum_shows_each_box_in_turn);
    RUN_TEST(a_wave_goes_through_the_boxes_on_the_hour);
    RUN_TEST(box_leds_follow_the_calibration);
    RUN_TEST(transitions_go_from_one_shape_to_the_other);
    RUN_TEST(surprise_plays_everything_but_never_twice_in_a_row);
    RUN_TEST(every_transition_ends_with_the_right_time);
    RUN_TEST(choosing_a_transition_plays_it_at_once);
    RUN_TEST(a_transition_does_not_come_back_after_49_days);
    RUN_TEST(changes_are_gradual);
    RUN_TEST(colours_keep_up_with_a_finger);
    RUN_TEST(a_countdown_takes_the_place_of_the_time);
    RUN_TEST(a_countdown_wakes_the_digits_of_a_clock_that_is_off);
    RUN_TEST(the_end_of_a_countdown_can_be_seen_at_night);
    RUN_TEST(waiting_for_the_time_is_never_black_nor_a_false_time);
    RUN_TEST(animations_stay_smooth_for_months);
    return UNITY_END();
}
