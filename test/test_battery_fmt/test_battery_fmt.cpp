#include <unity.h>
#include <string>
#include "core/battery.h"
#include "core/fmt_fr.h"

void setUp() {}
void tearDown() {}

static const char* kParis = "CET-1CEST,M3.5.0,M10.5.0/3";

void test_battery_endpoints_and_clamps() {
    TEST_ASSERT_EQUAL_UINT8(100, batteryPercent(4200));
    TEST_ASSERT_EQUAL_UINT8(100, batteryPercent(5000));
    TEST_ASSERT_EQUAL_UINT8(0, batteryPercent(3300));
    TEST_ASSERT_EQUAL_UINT8(0, batteryPercent(0));
}

void test_battery_is_non_decreasing() {
    uint8_t prev = 0;
    for (uint16_t mv = 3300; mv <= 4200; mv += 10) {
        uint8_t p = batteryPercent(mv);
        TEST_ASSERT_TRUE(p >= prev);
        prev = p;
    }
    TEST_ASSERT_TRUE(batteryPercent(3850) > 40 && batteryPercent(3850) < 80);
}

void test_date_fr_uses_french_uppercase_months_with_accents() {
    TEST_ASSERT_EQUAL_STRING("02 DÉC", dateFr(1796212800, kParis).c_str());
    TEST_ASSERT_EQUAL_STRING("15 FÉV", dateFr(1771156800, kParis).c_str());
    TEST_ASSERT_EQUAL_STRING("08 AOÛT", dateFr(1786190400, kParis).c_str());
}

void test_date_fr_follows_the_timezone_across_midnight() {
    // 2026-12-01 23:00 UTC is already 2 December in CET.
    TEST_ASSERT_EQUAL_STRING("02 DÉC", dateFr(1796166000, kParis).c_str());
    TEST_ASSERT_EQUAL_STRING("01 DÉC", dateFr(1796166000, "UTC0").c_str());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_battery_endpoints_and_clamps);
    RUN_TEST(test_battery_is_non_decreasing);
    RUN_TEST(test_date_fr_uses_french_uppercase_months_with_accents);
    RUN_TEST(test_date_fr_follows_the_timezone_across_midnight);
    return UNITY_END();
}
