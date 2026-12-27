#include <BootPolicy.h>
#include <unity.h>

using namespace bootpolicy;

void setUp() {}
void tearDown() {}

static void three_crashes_in_a_row_roll_back() {
    State s;
    TEST_ASSERT_TRUE(onBoot(s, Reset::Normal) == Action::Continue);  // restart right after the update
    TEST_ASSERT_TRUE(onBoot(s, Reset::Crash) == Action::Continue);
    TEST_ASSERT_TRUE(onBoot(s, Reset::Crash) == Action::Continue);
    TEST_ASSERT_TRUE(onBoot(s, Reset::Crash) == Action::Rollback);
    TEST_ASSERT_EQUAL(0, s.crashes);  // the previous firmware starts with a clean record
}

static void a_confirmed_firmware_still_rolls_back_when_it_loops() {
    State s{0, true};
    onBoot(s, Reset::Crash);
    onBoot(s, Reset::Crash);
    TEST_ASSERT_TRUE(onBoot(s, Reset::Crash) == Action::Rollback);
}

static void unplugging_the_clock_is_not_a_crash() {
    State s;
    for (int i = 0; i < 20; i++) TEST_ASSERT_TRUE(onBoot(s, Reset::Normal) == Action::Continue);
}

static void brownouts_count_only_on_trial() {
    State trial, trusted{0, true};
    onBoot(trial, Reset::Brownout);
    onBoot(trial, Reset::Brownout);
    TEST_ASSERT_TRUE(onBoot(trial, Reset::Brownout) == Action::Rollback);
    for (int i = 0; i < 20; i++) TEST_ASSERT_TRUE(onBoot(trusted, Reset::Brownout) == Action::Continue);
}

static void a_minute_of_health_clears_the_crashes() {
    State s{2, true};
    TEST_ASSERT_TRUE(onTick(s, kHealthyAfterMs - 1, true, false) == Action::Continue);
    TEST_ASSERT_EQUAL(2, s.crashes);
    TEST_ASSERT_TRUE(onTick(s, kHealthyAfterMs, true, false) == Action::Continue);
    TEST_ASSERT_EQUAL(0, s.crashes);
}

static void a_new_firmware_is_confirmed_once_healthy_and_online() {
    State s;
    TEST_ASSERT_TRUE(onTick(s, 1'000, true, false) == Action::Continue);
    TEST_ASSERT_TRUE(onTick(s, kHealthyAfterMs, true, false) == Action::Confirm);
    TEST_ASSERT_TRUE(onTick(s, kHealthyAfterMs + 1, true, false) == Action::Continue);
    TEST_ASSERT_TRUE(onTick(s, kOnlineDeadlineMs * 10, false, false) == Action::Continue);
}

static void a_new_firmware_that_never_gets_online_rolls_back() {
    State s;
    TEST_ASSERT_TRUE(onTick(s, kOnlineDeadlineMs - 1, false, false) == Action::Continue);
    TEST_ASSERT_TRUE(onTick(s, kOnlineDeadlineMs, false, true) == Action::Continue);  // setup in use
    TEST_ASSERT_TRUE(onTick(s, kOnlineDeadlineMs, false, false) == Action::Rollback);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(three_crashes_in_a_row_roll_back);
    RUN_TEST(a_confirmed_firmware_still_rolls_back_when_it_loops);
    RUN_TEST(unplugging_the_clock_is_not_a_crash);
    RUN_TEST(brownouts_count_only_on_trial);
    RUN_TEST(a_minute_of_health_clears_the_crashes);
    RUN_TEST(a_new_firmware_is_confirmed_once_healthy_and_online);
    RUN_TEST(a_new_firmware_that_never_gets_online_rolls_back);
    return UNITY_END();
}
