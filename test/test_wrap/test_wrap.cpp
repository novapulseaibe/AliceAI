#include <unity.h>
#include "core/wrap.h"

void setUp() {}
void tearDown() {}

static bool upTo10Bytes(const std::string& s) { return s.size() <= 10; }

void test_words_are_kept_whole_and_spaces_collapsed() {
    auto l = wrapText("un deux  trois\nquatre", upTo10Bytes);
    TEST_ASSERT_EQUAL_UINT(3, l.size());
    TEST_ASSERT_EQUAL_STRING("un deux", l[0].c_str());
    TEST_ASSERT_EQUAL_STRING("trois", l[1].c_str());
    TEST_ASSERT_EQUAL_STRING("quatre", l[2].c_str());
}

void test_long_word_is_cut_between_characters() {
    auto l = wrapText("abcdefghi\xC3\xA9z", upTo10Bytes);   // the 2-byte "é" does not fit after 9 bytes
    TEST_ASSERT_EQUAL_UINT(2, l.size());
    TEST_ASSERT_EQUAL_STRING("abcdefghi", l[0].c_str());
    TEST_ASSERT_EQUAL_STRING("\xC3\xA9z", l[1].c_str());
}

void test_empty_text_gives_no_line() {
    TEST_ASSERT_EQUAL_UINT(0, wrapText("", upTo10Bytes).size());
    TEST_ASSERT_EQUAL_UINT(0, wrapText("  \n ", upTo10Bytes).size());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_words_are_kept_whole_and_spaces_collapsed);
    RUN_TEST(test_long_word_is_cut_between_characters);
    RUN_TEST(test_empty_text_gives_no_line);
    return UNITY_END();
}
