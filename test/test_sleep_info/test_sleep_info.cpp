#include <unity.h>
#include "core/sleep_info.h"
#include "core/sync_policy.h"

void setUp() {}
void tearDown() {}

static NoteMeta note() {
    NoteMeta n;
    n.events = {{"Passe", "2026-12-24", "", ""}, {"Ce matin", "2026-12-25", "08:00", ""}, {"Demain", "2026-12-26", "09:00", ""}};
    n.tasks = {{"Sans date", "", false}, {"Faite", "2026-12-01", true}, {"Urgente", "2026-12-25", false}};
    return n;
}

void test_next_appointment_skips_the_past_and_includes_google() {
    SleepInfo i = sleepInfo({note()}, {{"g", "Google ce soir", "2026-12-25", "20:00"}}, "2026-12-25", "12:00");
    TEST_ASSERT_TRUE(i.hasEvent);
    TEST_ASSERT_EQUAL_STRING("Google ce soir", i.text.c_str());
}

void test_open_tasks_are_sorted_by_due_date() {
    SleepInfo i = sleepInfo({note()}, {}, "2026-12-25", "12:00");
    TEST_ASSERT_EQUAL(2, (int)i.openTasks);
    TEST_ASSERT_EQUAL_STRING("Urgente", i.tasks[0].c_str());
    TEST_ASSERT_EQUAL_STRING("Sans date", i.tasks[1].c_str());
}

void test_unset_clock_gives_no_appointment_and_nothing_at_all_is_empty() {
    TEST_ASSERT_FALSE(sleepInfo({note()}, {}, "", "").hasEvent);
    TEST_ASSERT_TRUE(sleepInfo({}, {}, "2026-12-25", "12:00").empty());
}

void test_retry_delay_doubles_and_is_capped() {
    TEST_ASSERT_EQUAL(30, retryDelayMin(0));
    TEST_ASSERT_EQUAL(60, retryDelayMin(1));
    TEST_ASSERT_EQUAL(240, retryDelayMin(3));
    TEST_ASSERT_EQUAL(240, retryDelayMin(50));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_next_appointment_skips_the_past_and_includes_google);
    RUN_TEST(test_open_tasks_are_sorted_by_due_date);
    RUN_TEST(test_unset_clock_gives_no_appointment_and_nothing_at_all_is_empty);
    RUN_TEST(test_retry_delay_doubles_and_is_capped);
    return UNITY_END();
}
