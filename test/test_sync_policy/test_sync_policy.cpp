#include <unity.h>
#include "core/sync_policy.h"

void setUp() {}
void tearDown() {}

void test_notes_that_cannot_be_sent_do_not_block_the_notes_behind_them() {
    TEST_ASSERT_FALSE(syncStopsQueue(SyncKind::Ok));
    TEST_ASSERT_FALSE(syncStopsQueue(SyncKind::ServerError));   // this note failed, the next may work
    TEST_ASSERT_FALSE(syncStopsQueue(SyncKind::LocalError));    // missing/empty WAV: skip it, keep going
}

void test_problems_that_hit_every_note_or_the_user_stop_the_queue() {
    TEST_ASSERT_TRUE(syncStopsQueue(SyncKind::AuthFailed));
    TEST_ASSERT_TRUE(syncStopsQueue(SyncKind::NetworkError));
    TEST_ASSERT_TRUE(syncStopsQueue(SyncKind::Aborted));        // user tapped: recording comes first
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_notes_that_cannot_be_sent_do_not_block_the_notes_behind_them);
    RUN_TEST(test_problems_that_hit_every_note_or_the_user_stop_the_queue);
    return UNITY_END();
}
