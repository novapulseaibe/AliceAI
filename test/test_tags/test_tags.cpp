#include <unity.h>
#include <string>
#include <vector>
#include "core/tags.h"

void setUp() {}
void tearDown() {}

using V = std::vector<std::string>;

static size_t codePoints(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) n++;
    return n;
}

void test_sanitize_trims_drops_empty_and_dedupes_ignoring_ascii_case() {
    V out = sanitizeTagList({"  Idée ", "", "   ", "idée", "Projet", "PROJET", "projet", "Été", "été"});
    TEST_ASSERT_EQUAL_UINT(4, out.size());           // "Idée"="idée" (only the ASCII "I" differs); "Été" != "été" (accents are not folded)
    TEST_ASSERT_EQUAL_STRING("Idée", out[0].c_str());   // first spelling wins, trimmed
    TEST_ASSERT_EQUAL_STRING("Projet", out[1].c_str());
    TEST_ASSERT_EQUAL_STRING("Été", out[2].c_str());
    TEST_ASSERT_EQUAL_STRING("été", out[3].c_str());
}

void test_sanitize_strips_control_characters_and_clamps_length_without_cutting_utf8() {
    V out = sanitizeTagList({"a\tb\nc", std::string(10, 'x') + "\xC3\xA9" + std::string(40, 'y')});
    TEST_ASSERT_EQUAL_STRING("abc", out[0].c_str());
    TEST_ASSERT_EQUAL_UINT(kMaxTagLen, codePoints(out[1]));
    TEST_ASSERT_TRUE(out[1].find("\xC3\xA9") != std::string::npos);   // the accent survived whole
}

void test_sanitize_caps_the_list() {
    V many;
    for (int i = 0; i < 40; i++) many.push_back("t" + std::to_string(i));
    TEST_ASSERT_EQUAL_UINT(kMaxTagList, sanitizeTagList(many).size());
}

void test_json_roundtrip_and_rejects_garbage() {
    V out;
    TEST_ASSERT_TRUE(tagListFromJson(tagListToJson({"café", "projet"}), out));
    TEST_ASSERT_EQUAL_UINT(2, out.size());
    TEST_ASSERT_EQUAL_STRING("café", out[0].c_str());
    TEST_ASSERT_TRUE(tagListFromJson("{\"tags\":[]}", out) && out.empty());
    TEST_ASSERT_FALSE(tagListFromJson("pas du json", out));
    TEST_ASSERT_FALSE(tagListFromJson("{\"tags\":\"x\"}", out));
    TEST_ASSERT_FALSE(tagListFromJson("[\"a\"]", out));
    TEST_ASSERT_FALSE(tagListFromJson("{\"tags\":[\"" + std::string(5000, 'a') + "\"]}", out));   // > 4 KB
}

void test_json_ignores_non_string_entries_and_sanitizes() {
    V out;
    TEST_ASSERT_TRUE(tagListFromJson("{\"tags\":[\"a\",3,null,\" A \",\"b\"]}", out));
    TEST_ASSERT_EQUAL_UINT(2, out.size());
    TEST_ASSERT_EQUAL_STRING("a", out[0].c_str());
    TEST_ASSERT_EQUAL_STRING("b", out[1].c_str());
}

void test_merge_keeps_user_tags_first_then_new_server_tags_up_to_the_cap() {
    V out = mergeTags({"travail", "Urgent"}, {"urgent", "api", "idée", "x"}, 4);
    TEST_ASSERT_EQUAL_UINT(4, out.size());
    TEST_ASSERT_EQUAL_STRING("travail", out[0].c_str());
    TEST_ASSERT_EQUAL_STRING("Urgent", out[1].c_str());
    TEST_ASSERT_EQUAL_STRING("api", out[2].c_str());
    TEST_ASSERT_EQUAL_STRING("idée", out[3].c_str());
}

void test_picker_cursor_wraps_through_tags_then_validate_row() {
    TagPicker p({"a", "b"});
    TEST_ASSERT_EQUAL_UINT(3, p.rows());   // a, b, Valider
    TEST_ASSERT_EQUAL_UINT(0, p.cursor());
    p.next(); p.next();
    TEST_ASSERT_TRUE(p.onValidateRow());
    p.next();
    TEST_ASSERT_EQUAL_UINT(0, p.cursor());   // wraps
}

void test_picker_press_toggles_a_tag_and_validates_on_the_last_row() {
    TagPicker p({"a", "b", "c"});
    TEST_ASSERT_FALSE(p.press());            // a on
    p.next(); p.next();
    TEST_ASSERT_FALSE(p.press());            // c on
    TEST_ASSERT_TRUE(p.checked(0) && !p.checked(1) && p.checked(2));
    p.next();
    TEST_ASSERT_TRUE(p.onValidateRow());
    TEST_ASSERT_TRUE(p.press());             // validate
    V sel = p.selected();
    TEST_ASSERT_EQUAL_UINT(2, sel.size());
    TEST_ASSERT_EQUAL_STRING("a", sel[0].c_str());
    TEST_ASSERT_EQUAL_STRING("c", sel[1].c_str());
}

void test_picker_prev_goes_up_and_wraps_to_the_validate_row() {
    TagPicker p({"a", "b"});
    p.prev();
    TEST_ASSERT_TRUE(p.onValidateRow());      // from the top, up wraps to Valider
    p.prev();
    TEST_ASSERT_EQUAL_UINT(1, p.cursor());
    p.next();
    TEST_ASSERT_TRUE(p.onValidateRow());
    p.next();
    TEST_ASSERT_EQUAL_UINT(0, p.cursor());
}

void test_picker_press_twice_unchecks() {
    TagPicker p({"a"});
    p.press(); p.press();
    TEST_ASSERT_TRUE(p.selected().empty());
}

void test_picker_empty_list_only_has_the_validate_row() {
    TagPicker p({});
    TEST_ASSERT_EQUAL_UINT(1, p.rows());
    TEST_ASSERT_TRUE(p.onValidateRow());
    TEST_ASSERT_TRUE(p.press());
    TEST_ASSERT_TRUE(p.selected().empty());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_sanitize_trims_drops_empty_and_dedupes_ignoring_ascii_case);
    RUN_TEST(test_sanitize_strips_control_characters_and_clamps_length_without_cutting_utf8);
    RUN_TEST(test_sanitize_caps_the_list);
    RUN_TEST(test_json_roundtrip_and_rejects_garbage);
    RUN_TEST(test_json_ignores_non_string_entries_and_sanitizes);
    RUN_TEST(test_merge_keeps_user_tags_first_then_new_server_tags_up_to_the_cap);
    RUN_TEST(test_picker_cursor_wraps_through_tags_then_validate_row);
    RUN_TEST(test_picker_press_toggles_a_tag_and_validates_on_the_last_row);
    RUN_TEST(test_picker_prev_goes_up_and_wraps_to_the_validate_row);
    RUN_TEST(test_picker_press_twice_unchecks);
    RUN_TEST(test_picker_empty_list_only_has_the_validate_row);
    return UNITY_END();
}
