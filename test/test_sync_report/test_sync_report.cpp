#include <unity.h>
#include <string>
#include "core/sync_report.h"

void setUp() {}
void tearDown() {}

static size_t codePoints(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) n++;
    return n;
}

void test_wifi_results_map_to_distinct_problems() {
    TEST_ASSERT_TRUE(problemFromWifi(WifiResult::Ok) == SyncProblem::None);
    TEST_ASSERT_TRUE(problemFromWifi(WifiResult::NoneSaved) == SyncProblem::NoWifiSaved);
    TEST_ASSERT_TRUE(problemFromWifi(WifiResult::NotFound) == SyncProblem::WifiNotFound);
    TEST_ASSERT_TRUE(problemFromWifi(WifiResult::JoinFailed) == SyncProblem::WifiJoinFailed);
}

void test_sync_kinds_map_to_problems_and_user_abort_is_not_a_problem() {
    TEST_ASSERT_TRUE(problemFromSync(SyncKind::Ok) == SyncProblem::None);
    TEST_ASSERT_TRUE(problemFromSync(SyncKind::Aborted) == SyncProblem::None);   // the user touched the screen on purpose
    TEST_ASSERT_TRUE(problemFromSync(SyncKind::NetworkError) == SyncProblem::ServerUnreachable);
    TEST_ASSERT_TRUE(problemFromSync(SyncKind::AuthFailed) == SyncProblem::AuthFailed);
    TEST_ASSERT_TRUE(problemFromSync(SyncKind::ServerError) == SyncProblem::ServerError);
    TEST_ASSERT_TRUE(problemFromSync(SyncKind::LocalError) == SyncProblem::LocalError);
}

void test_every_message_fits_the_200px_screen_and_is_never_empty() {
    const SyncProblem all[] = {SyncProblem::LowBattery, SyncProblem::ConfigIncomplete, SyncProblem::NoWifiSaved,
        SyncProblem::WifiNotFound, SyncProblem::WifiJoinFailed, SyncProblem::ServerUnreachable, SyncProblem::AuthFailed,
        SyncProblem::ServerError, SyncProblem::LocalError};
    const std::string longDetail(80, 'x');
    for (SyncProblem p : all) {
        for (const std::string& d : {std::string(), longDetail}) {
            std::string l1, l2;
            describeProblem(p, d, l1, l2);
            TEST_ASSERT_TRUE_MESSAGE(!l1.empty() && !l2.empty(), "empty line");
            TEST_ASSERT_TRUE_MESSAGE(codePoints(l1) <= 24, l1.c_str());
            TEST_ASSERT_TRUE_MESSAGE(codePoints(l2) <= 24, l2.c_str());
        }
    }
}

void test_unreachable_server_shows_where_the_device_tried_to_connect() {
    std::string l1, l2;
    describeProblem(SyncProblem::ServerUnreachable, "10.171.232.107:8787", l1, l2);
    TEST_ASSERT_EQUAL_STRING("Serveur injoignable", l1.c_str());
    TEST_ASSERT_EQUAL_STRING("10.171.232.107:8787", l2.c_str());
}

void test_long_host_is_cut_with_two_dots_without_splitting_a_character() {
    std::string l1, l2;
    describeProblem(SyncProblem::ServerUnreachable, std::string(10, 'a') + "\xC3\xA9" + std::string(40, 'b'), l1, l2);
    TEST_ASSERT_EQUAL_UINT(24, codePoints(l2));
    TEST_ASSERT_TRUE(l2.size() >= 2 && l2.substr(l2.size() - 2) == "..");
}

void test_server_error_shows_the_http_code_or_says_the_reply_was_unusable() {
    std::string l1, l2;
    describeProblem(SyncProblem::ServerError, "Code HTTP 404", l1, l2);
    TEST_ASSERT_EQUAL_STRING("Code HTTP 404", l2.c_str());
    describeProblem(SyncProblem::ServerError, "", l1, l2);
    TEST_ASSERT_EQUAL_STRING("Réponse inutilisable", l2.c_str());
}

void test_no_problem_describes_nothing() {
    std::string l1 = "x", l2 = "y";
    describeProblem(SyncProblem::None, "", l1, l2);
    TEST_ASSERT_TRUE(l1.empty() && l2.empty());
}

void test_http_status_label_only_for_real_errors() {
    TEST_ASSERT_EQUAL_STRING("Code HTTP 404", httpStatusDetail(404).c_str());
    TEST_ASSERT_EQUAL_STRING("Code HTTP 502", httpStatusDetail(502).c_str());
    TEST_ASSERT_EQUAL_STRING("", httpStatusDetail(200).c_str());   // 200 with a bad body: "Réponse inutilisable"
    TEST_ASSERT_EQUAL_STRING("", httpStatusDetail(0).c_str());     // never got a status
}

void test_server_label_hides_default_ports() {
    TEST_ASSERT_EQUAL_STRING("n8n.example.com", serverLabel("n8n.example.com", 443, true).c_str());
    TEST_ASSERT_EQUAL_STRING("n8n.example.com", serverLabel("n8n.example.com", 80, false).c_str());
    TEST_ASSERT_EQUAL_STRING("10.171.232.107:8787", serverLabel("10.171.232.107", 8787, false).c_str());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_wifi_results_map_to_distinct_problems);
    RUN_TEST(test_sync_kinds_map_to_problems_and_user_abort_is_not_a_problem);
    RUN_TEST(test_every_message_fits_the_200px_screen_and_is_never_empty);
    RUN_TEST(test_unreachable_server_shows_where_the_device_tried_to_connect);
    RUN_TEST(test_long_host_is_cut_with_two_dots_without_splitting_a_character);
    RUN_TEST(test_server_error_shows_the_http_code_or_says_the_reply_was_unusable);
    RUN_TEST(test_no_problem_describes_nothing);
    RUN_TEST(test_http_status_label_only_for_real_errors);
    RUN_TEST(test_server_label_hides_default_ports);
    return UNITY_END();
}
