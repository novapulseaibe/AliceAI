#include <unity.h>
#include <string>
#include "core/ids.h"

void setUp() {}
void tearDown() {}

void test_valid_clock_id_has_date_prefix_and_random_suffix() {
    std::string id = makeNoteId(1796000000, 0xAB12);
    TEST_ASSERT_EQUAL_STRING("2026", id.substr(0, 4).c_str());
    TEST_ASSERT_EQUAL_STRING("-ab12", id.substr(id.size() - 5).c_str());
    TEST_ASSERT_EQUAL_UINT(20, id.size());
    TEST_ASSERT_TRUE(isValidNoteId(id));
}

void test_note_path_uses_year_and_month_folders() {
    TEST_ASSERT_EQUAL_STRING("/notes/2026/12/20261202T143205-ab12.wav",
                             notePath("20261202T143205-ab12", "wav").c_str());
}

void test_unset_clock_gives_unsorted_id_and_path() {
    std::string id = makeNoteId(0, 0xDEADBEEF);
    TEST_ASSERT_EQUAL_STRING("udeadbeef", id.c_str());
    TEST_ASSERT_TRUE(isValidNoteId(id));
    TEST_ASSERT_EQUAL_STRING("/notes/unsorted/udeadbeef.json", notePath(id, "json").c_str());
}

void test_same_second_different_random_gives_different_ids() {
    TEST_ASSERT_TRUE(makeNoteId(1796000000, 0x0001) != makeNoteId(1796000000, 0x0002));
    TEST_ASSERT_TRUE(makeNoteId(0, 0x00000001) != makeNoteId(0, 0x00000002));
}

void test_invalid_ids_are_rejected() {
    TEST_ASSERT_FALSE(isValidNoteId(""));
    TEST_ASSERT_FALSE(isValidNoteId("../x"));
    TEST_ASSERT_FALSE(isValidNoteId("a/b"));
    TEST_ASSERT_FALSE(isValidNoteId("a b"));
    TEST_ASSERT_FALSE(isValidNoteId("x.wav"));
    TEST_ASSERT_FALSE(isValidNoteId(std::string(41, 'a')));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_valid_clock_id_has_date_prefix_and_random_suffix);
    RUN_TEST(test_note_path_uses_year_and_month_folders);
    RUN_TEST(test_unset_clock_gives_unsorted_id_and_path);
    RUN_TEST(test_same_second_different_random_gives_different_ids);
    RUN_TEST(test_invalid_ids_are_rejected);
    return UNITY_END();
}
