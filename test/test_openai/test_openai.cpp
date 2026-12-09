#include <unity.h>
#include <cstdlib>
#include <ctime>
#include <string>
#include <ArduinoJson.h>
#include "core/meta.h"
#include "core/openai.h"

void setUp() {}
void tearDown() {}

static const char* kId = "20261202T143205-ab12";

static std::string chatReply(const std::string& content) {
    JsonDocument d;
    d["choices"][0]["message"]["content"] = content;
    std::string s;
    serializeJson(d, s);
    return s;
}

static NoteMeta applied(const std::string& noteJson) {
    NoteMeta m;
    m.id = kId;
    std::string md;
    TEST_ASSERT_TRUE(applyServerResponse(m, noteJson, md));
    return m;
}

void test_api_key_must_be_a_single_clean_token() {
    TEST_ASSERT_TRUE(isValidApiKey("sk-proj-Ab_12-cd"));
    TEST_ASSERT_FALSE(isValidApiKey(""));
    TEST_ASSERT_FALSE(isValidApiKey("abc"));
    TEST_ASSERT_FALSE(isValidApiKey("sk-abc def"));
    TEST_ASSERT_FALSE(isValidApiKey("sk-abc\r\nX-Evil: 1"));
}

void test_masked_key_only_shows_the_last_four_characters() {
    TEST_ASSERT_EQUAL_STRING("sk-...wxyz", maskApiKey("sk-proj-SECRETSECRETwxyz").c_str());
    TEST_ASSERT_EQUAL_STRING("sk-...", maskApiKey("sk-short").c_str());
}

void test_calendar_hint_gives_the_note_day_and_the_next_14() {
    setenv("TZ", "UTC0", 1);
    tzset();
    std::string h = calendarHint(1796221925);   // 2026-12-02 14:32:05 UTC, a Wednesday
    TEST_ASSERT_EQUAL_INT(0, h.find("mercredi 2026-12-02. Calendrier : jeudi 2026-12-03, "));
    TEST_ASSERT_TRUE(h.find("mercredi 2026-12-16") != std::string::npos);
    TEST_ASSERT_TRUE(h.find("2026-12-17") == std::string::npos);
}

void test_structure_request_is_valid_json_with_date_and_transcript() {
    JsonDocument d;
    TEST_ASSERT_TRUE(deserializeJson(d, buildStructureRequest("Il dit \"bonjour\"\n", "mercredi 2026-12-02")) ==
                     DeserializationError::Ok);
    std::string system = d["messages"][0]["content"] | "";
    TEST_ASSERT_TRUE(system.find("mercredi 2026-12-02") != std::string::npos);
    TEST_ASSERT_TRUE(system.find("{date}") == std::string::npos);
    TEST_ASSERT_EQUAL_STRING("Il dit \"bonjour\"\n", d["messages"][1]["content"].as<const char*>());
    TEST_ASSERT_EQUAL_STRING("json_object", d["response_format"]["type"].as<const char*>());
}

void test_transcription_reply_is_parsed_and_trimmed() {
    std::string t = "x";
    TEST_ASSERT_TRUE(parseTranscription("{\"text\":\"  Bonjour \\n\"}", t));
    TEST_ASSERT_EQUAL_STRING("Bonjour", t.c_str());
    TEST_ASSERT_TRUE(parseTranscription("{\"text\":\"\"}", t));
    TEST_ASSERT_EQUAL_STRING("", t.c_str());
    TEST_ASSERT_FALSE(parseTranscription("{\"error\":{}}", t));
    TEST_ASSERT_FALSE(parseTranscription("<html>", t));
}

void test_note_takes_title_tasks_and_events_from_the_model() {
    NoteMeta m = applied(openAiNoteJson(kId, "Le texte", chatReply(
        "{\"titre\":\"Dentiste\",\"resume\":\"R\",\"tags\":[\"santé\"],"
        "\"taches\":[{\"texte\":\"Appeler\",\"echeance\":null}],"
        "\"rdv\":[{\"texte\":\"Dentiste\",\"date\":\"2026-12-09\",\"heure\":\"14:30\"}]}")));
    TEST_ASSERT_EQUAL_STRING("Dentiste", m.title.c_str());
    TEST_ASSERT_EQUAL_UINT(1, m.tags.size());
    TEST_ASSERT_EQUAL_UINT(1, m.tasks.size());
    TEST_ASSERT_EQUAL_UINT(1, m.events.size());
}

void test_failed_summary_never_fails_the_note() {
    const std::string bad[] = {"", "<html>", chatReply("pas du json"), chatReply("{\"titre\":\"\"}")};
    for (const auto& b : bad) {
        NoteMeta m = applied(openAiNoteJson(kId, "Acheter du pain", b));
        TEST_ASSERT_EQUAL_STRING("Acheter du pain", m.title.c_str());
    }
}

void test_long_fallback_title_is_cut_between_characters() {
    std::string text = "a";
    for (int i = 0; i < 40; i++) text += "é";                      // 81 bytes
    NoteMeta m = applied(openAiNoteJson(kId, text, ""));
    TEST_ASSERT_EQUAL_UINT(59, m.title.size());                    // 1 + 29 whole "é"
}

void test_silent_recording_gives_an_empty_note() {
    TEST_ASSERT_EQUAL_STRING("Note vide", applied(openAiNoteJson(kId, "", "")).title.c_str());
}

void test_multipart_carries_model_language_and_file() {
    Multipart m = buildTranscriptionMultipart("B");
    TEST_ASSERT_EQUAL_STRING("multipart/form-data; boundary=B", m.contentType.c_str());
    TEST_ASSERT_TRUE(m.head.find("name=\"model\"\r\n\r\ngpt-4o-mini-transcribe\r\n") != std::string::npos);
    TEST_ASSERT_TRUE(m.head.find("name=\"language\"\r\n\r\nfr\r\n") != std::string::npos);
    TEST_ASSERT_TRUE(m.head.find("name=\"file\"; filename=\"note.wav\"") != std::string::npos);
    TEST_ASSERT_EQUAL_STRING("\r\n--B--\r\n", m.tail.c_str());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_api_key_must_be_a_single_clean_token);
    RUN_TEST(test_masked_key_only_shows_the_last_four_characters);
    RUN_TEST(test_calendar_hint_gives_the_note_day_and_the_next_14);
    RUN_TEST(test_structure_request_is_valid_json_with_date_and_transcript);
    RUN_TEST(test_transcription_reply_is_parsed_and_trimmed);
    RUN_TEST(test_note_takes_title_tasks_and_events_from_the_model);
    RUN_TEST(test_failed_summary_never_fails_the_note);
    RUN_TEST(test_long_fallback_title_is_cut_between_characters);
    RUN_TEST(test_silent_recording_gives_an_empty_note);
    RUN_TEST(test_multipart_carries_model_language_and_file);
    return UNITY_END();
}
