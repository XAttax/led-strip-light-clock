#include <Countdown.h>
#include <unity.h>

using State = Countdown::State;

void setUp() {}
void tearDown() {}

// Just before the milliseconds wrap around, after 49 days: everything must work across it.
constexpr uint32_t kNow = 0xffffffff - 30'000;

static void it_runs_then_calls_then_goes_away() {
    Countdown timer;
    TEST_ASSERT_TRUE(timer.view(kNow).state == State::Idle);
    TEST_ASSERT_FALSE(timer.update(kNow));
    timer.start(90, kNow);
    TEST_ASSERT_EQUAL(90'000, timer.view(kNow).leftMs);
    TEST_ASSERT_FALSE(timer.update(kNow + 60'000));
    TEST_ASSERT_EQUAL(30'000, timer.view(kNow + 60'000).leftMs);
    TEST_ASSERT_FALSE(timer.update(kNow + 89'999));
    TEST_ASSERT_EQUAL(0, timer.view(kNow + 90'005).leftMs);  // even if nobody has called update yet
    TEST_ASSERT_TRUE(timer.update(kNow + 90'005));
    TEST_ASSERT_TRUE(timer.view(kNow + 90'005).state == State::Done);
    TEST_ASSERT_FALSE(timer.update(kNow + 149'000));
    TEST_ASSERT_TRUE(timer.update(kNow + 150'001));
    TEST_ASSERT_TRUE(timer.view(kNow + 150'001).state == State::Idle);
}

static void a_pause_stops_the_time() {
    Countdown timer;
    TEST_ASSERT_FALSE(timer.pause(kNow));
    TEST_ASSERT_FALSE(timer.resume(kNow));
    timer.start(60, kNow);
    TEST_ASSERT_TRUE(timer.pause(kNow + 20'000));
    TEST_ASSERT_FALSE(timer.update(kNow + 500'000));
    TEST_ASSERT_EQUAL(40'000, timer.view(kNow + 500'000).leftMs);
    TEST_ASSERT_TRUE(timer.resume(kNow + 500'000));
    TEST_ASSERT_EQUAL(39'000, timer.view(kNow + 501'000).leftMs);
    TEST_ASSERT_TRUE(timer.update(kNow + 540'000));
    TEST_ASSERT_FALSE(timer.pause(kNow + 540'000));  // too late
}

static void minutes_can_be_added_at_any_time() {
    Countdown timer;
    TEST_ASSERT_FALSE(timer.add(60, kNow));
    timer.start(60, kNow);
    TEST_ASSERT_TRUE(timer.add(60, kNow + 10'000));
    TEST_ASSERT_EQUAL(110'000, timer.view(kNow + 10'000).leftMs);
    TEST_ASSERT_EQUAL(120'000, timer.view(kNow + 10'000).durationMs);
    timer.pause(kNow + 20'000);
    TEST_ASSERT_TRUE(timer.add(30, kNow + 90'000));
    TEST_ASSERT_EQUAL(130'000, timer.view(kNow + 90'000).leftMs);
    TEST_ASSERT_TRUE(timer.view(kNow + 90'000).state == State::Paused);
    timer.resume(kNow + 90'000);
    TEST_ASSERT_TRUE(timer.add(60, kNow + 90'000 + 131'000));  // it was over: one more minute
    TEST_ASSERT_TRUE(timer.view(kNow + 221'000).state == State::Running);
    TEST_ASSERT_EQUAL(60'000, timer.view(kNow + 221'000).leftMs);
    TEST_ASSERT_EQUAL(60'000, timer.view(kNow + 221'000).durationMs);
}

static void it_never_exceeds_a_day() {
    Countdown timer;
    timer.start(500'000, kNow);
    TEST_ASSERT_EQUAL(Countdown::kMostSeconds * 1000, timer.view(kNow).leftMs);
    timer.add(Countdown::kMostSeconds, kNow + 5'000);
    TEST_ASSERT_EQUAL(Countdown::kMostSeconds * 1000, timer.view(kNow + 5'000).leftMs);
    TEST_ASSERT_EQUAL(Countdown::kMostSeconds * 1000, timer.view(kNow + 5'000).durationMs);
    TEST_ASSERT_FALSE(timer.update(kNow + 86'000'000));
    TEST_ASSERT_TRUE(timer.update(kNow + 86'404'001));
}

static void stopping_and_starting_again() {
    Countdown timer;
    timer.start(60, kNow);
    timer.stop();
    TEST_ASSERT_TRUE(timer.view(kNow).state == State::Idle);
    TEST_ASSERT_FALSE(timer.update(kNow + 60'000));
    timer.start(60, kNow);
    timer.start(5, kNow + 1'000);
    TEST_ASSERT_EQUAL(5'000, timer.view(kNow + 1'000).leftMs);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(it_runs_then_calls_then_goes_away);
    RUN_TEST(a_pause_stops_the_time);
    RUN_TEST(minutes_can_be_added_at_any_time);
    RUN_TEST(it_never_exceeds_a_day);
    RUN_TEST(stopping_and_starting_again);
    return UNITY_END();
}
