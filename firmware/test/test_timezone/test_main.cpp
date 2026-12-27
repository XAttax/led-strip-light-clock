#include <LocalTime.h>
#include <unity.h>

#include <cstdlib>
#include <ctime>

void setUp() {
    setenv("TZ", kTimezone, 1);
    tzset();
}
void tearDown() {}

static int hourAt(int year, int month, int day, int hour, int minute) {
    tm utc{};
    utc.tm_year = year - 1900;
    utc.tm_mon = month - 1;
    utc.tm_mday = day;
    utc.tm_hour = hour;
    utc.tm_min = minute;
    const time_t t = timegm(&utc);
    tm local{};
    localtime_r(&t, &local);
    return local.tm_hour;
}

static void summer_time_starts_on_the_french_date() {
    TEST_ASSERT_EQUAL(1, hourAt(2026, 3, 29, 0, 59));
    TEST_ASSERT_EQUAL(3, hourAt(2026, 3, 29, 1, 0));
    TEST_ASSERT_EQUAL(1, hourAt(2027, 3, 28, 0, 59));
    TEST_ASSERT_EQUAL(3, hourAt(2027, 3, 28, 1, 0));
}

static void winter_time_starts_on_the_french_date() {
    TEST_ASSERT_EQUAL(2, hourAt(2026, 10, 25, 0, 59));
    TEST_ASSERT_EQUAL(2, hourAt(2026, 10, 25, 1, 0));
    TEST_ASSERT_EQUAL(2, hourAt(2027, 10, 31, 0, 59));
    TEST_ASSERT_EQUAL(2, hourAt(2027, 10, 31, 1, 0));
}

static void the_american_dates_change_nothing() {
    TEST_ASSERT_EQUAL(13, hourAt(2026, 3, 8, 12, 0));
    TEST_ASSERT_EQUAL(13, hourAt(2026, 3, 20, 12, 0));   // v1 was one hour ahead here
    TEST_ASSERT_EQUAL(13, hourAt(2026, 10, 28, 12, 0));  // and here
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(summer_time_starts_on_the_french_date);
    RUN_TEST(winter_time_starts_on_the_french_date);
    RUN_TEST(the_american_dates_change_nothing);
    return UNITY_END();
}
