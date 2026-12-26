#include <unity.h>
#include <string>
#include <vector>
#include <ArduinoJson.h>
#include "core/meta.h"

void setUp() {}
void tearDown() {}

static NoteMeta sample(const char* id = "20261202T143205-ab12", time_t at = 1796000000) {
    NoteMeta m;
    m.id = id;
    m.recordedAt = at;
    m.durationMs = 12345;
    m.status = Status::Pending;
    m.attempts = 2;
    return m;
}

static const char* kGoodResponse =
    "{\"id\":\"20261202T143205-ab12\",\"titre\":\"Idée d'appli\",\"resume\":\"Un résumé\","
    "\"tags\":[\"app\",\"idée\"],\"texte\":\"Corps de la note\"}";

void test_json_roundtrip_keeps_fields_and_accents() {
    NoteMeta m = sample();
    m.status = Status::Done;
    m.title = "Idée d'été";
    m.summary = "Résumé à garder";
    m.tags = {"café", "projet"};
    NoteMeta out;
    TEST_ASSERT_TRUE(metaFromJson(metaToJson(m), out));
    TEST_ASSERT_EQUAL_STRING(m.id.c_str(), out.id.c_str());
    TEST_ASSERT_EQUAL_INT64(m.recordedAt, out.recordedAt);
    TEST_ASSERT_EQUAL_UINT32(12345, out.durationMs);
    TEST_ASSERT_TRUE(out.status == Status::Done);
    TEST_ASSERT_EQUAL_UINT8(2, out.attempts);
    TEST_ASSERT_EQUAL_STRING("Idée d'été", out.title.c_str());
    TEST_ASSERT_EQUAL_STRING("Résumé à garder", out.summary.c_str());
    TEST_ASSERT_EQUAL_UINT(2, out.tags.size());
    TEST_ASSERT_EQUAL_STRING("café", out.tags[0].c_str());
}

void test_metaFromJson_rejects_forged_id_and_oversized_input() {
    NoteMeta out;
    TEST_ASSERT_FALSE(metaFromJson("{\"id\":\"../../x\",\"status\":\"pending\"}", out));
    TEST_ASSERT_FALSE(metaFromJson(std::string(9000, ' ') + metaToJson(sample()), out));
    TEST_ASSERT_FALSE(metaFromJson("not json", out));
}

void test_valid_response_marks_done_and_builds_markdown() {
    NoteMeta m = sample();
    std::string md;
    TEST_ASSERT_TRUE(applyServerResponse(m, kGoodResponse, md));
    TEST_ASSERT_TRUE(m.status == Status::Done);
    TEST_ASSERT_EQUAL_STRING("Idée d'appli", m.title.c_str());
    TEST_ASSERT_EQUAL_STRING("Un résumé", m.summary.c_str());
    TEST_ASSERT_EQUAL_UINT(2, m.tags.size());
    TEST_ASSERT_TRUE(md.find("# Idée d'appli") != std::string::npos);
    TEST_ASSERT_TRUE(md.find("Corps de la note") != std::string::npos);
}

void test_bad_responses_are_rejected_and_leave_meta_untouched() {
    const char* bad[] = {
        "{\"id\":\"20261202T143205-ab12\",\"titre\":\"T\",\"resume\":\"R\",\"tags\":[\"a\"],\"texte\":\"Cor",  // tronqué
        "{\"id\":\"autre-id\",\"titre\":\"T\",\"resume\":\"R\",\"tags\":[],\"texte\":\"x\"}",                 // mauvais id
        "{\"id\":\"20261202T143205-ab12\",\"resume\":\"R\",\"tags\":[],\"texte\":\"x\"}",                     // titre absent
        "{\"id\":\"20261202T143205-ab12\",\"titre\":\"\",\"resume\":\"R\",\"tags\":[],\"texte\":\"x\"}",      // titre vide
        "",
    };
    for (const char* b : bad) {
        NoteMeta m = sample();
        std::string before = metaToJson(m), md = "untouched";
        TEST_ASSERT_FALSE_MESSAGE(applyServerResponse(m, b, md), b);
        TEST_ASSERT_EQUAL_STRING(before.c_str(), metaToJson(m).c_str());
        TEST_ASSERT_EQUAL_STRING("untouched", md.c_str());
    }
}

void test_applying_same_response_twice_is_idempotent() {
    NoteMeta m = sample();
    std::string md1, md2;
    TEST_ASSERT_TRUE(applyServerResponse(m, kGoodResponse, md1));
    std::string once = metaToJson(m);
    TEST_ASSERT_TRUE(applyServerResponse(m, kGoodResponse, md2));
    TEST_ASSERT_EQUAL_STRING(once.c_str(), metaToJson(m).c_str());
    TEST_ASSERT_EQUAL_STRING(md1.c_str(), md2.c_str());
}

void test_oversized_server_fields_are_clamped_so_the_note_stays_readable() {
    std::string title = "a";
    for (int i = 0; i < 100; i++) title += "\xE2\x82\xAC";   // 3-byte euro signs: a byte cut would split one
    std::string json = "{\"id\":\"20261202T143205-ab12\",\"titre\":\"" + title + "\",\"resume\":\"" +
                       std::string(30000, 'r') + "\",\"texte\":\"t\",\"tags\":[";
    for (int i = 0; i < 200; i++) json += std::string(i ? "," : "") + "\"" + std::string(100, 'g') + "\"";
    json += "]}";
    TEST_ASSERT_TRUE(json.size() < 64 * 1024);
    NoteMeta m = sample("20261202T143205-ab12", 1796000000);
    std::string md;
    TEST_ASSERT_TRUE(applyServerResponse(m, json, md));
    NoteMeta back;
    TEST_ASSERT_TRUE(metaFromJson(metaToJson(m), back));          // would be rejected (> 8 KB) and the note lost
    TEST_ASSERT_EQUAL_UINT(118, m.title.size());                  // 1 + 39 whole euro signs, no split character
    TEST_ASSERT_TRUE(m.tags.size() <= 10);
}

void test_index_is_newest_first_and_has_no_full_text() {
    NoteMeta older = sample("20261201T100000-0001", 1795900000);
    NoteMeta newer = sample("20261202T100000-0002", 1796000000);
    newer.title = "Récent";
    std::string idx = buildIndexJson({older, newer});
    JsonDocument doc;
    TEST_ASSERT_TRUE(deserializeJson(doc, idx) == DeserializationError::Ok);
    TEST_ASSERT_EQUAL_UINT(2, doc.as<JsonArray>().size());
    TEST_ASSERT_EQUAL_STRING("20261202T100000-0002", doc[0]["id"].as<const char*>());
    TEST_ASSERT_EQUAL_STRING("20261201T100000-0001", doc[1]["id"].as<const char*>());
    TEST_ASSERT_TRUE(idx.find("texte") == std::string::npos);
}

static std::string responseWithTasks(const std::string& tasksJson) {
    return "{\"id\":\"20261202T143205-ab12\",\"titre\":\"Cuisine\",\"resume\":\"R\",\"tags\":[],\"texte\":\"t\",\"taches\":" +
           tasksJson + "}";
}

void test_tasks_are_parsed_with_valid_due_dates_only() {
    NoteMeta m = sample();
    std::string md;
    TEST_ASSERT_TRUE(applyServerResponse(m, responseWithTasks(
        "[{\"texte\":\"Nettoyer la cuisine\",\"echeance\":\"2026-12-05\"},"
        "{\"texte\":\"Sortir Lenny\",\"echeance\":null},"
        "{\"texte\":\"Commander du filament\",\"echeance\":\"demain\"},"
        "{\"texte\":\"\",\"echeance\":\"2026-12-06\"},"
        "{\"echeance\":\"2026-12-07\"}]"), md));
    TEST_ASSERT_EQUAL_UINT(3, m.tasks.size());                       // empty / missing text dropped
    TEST_ASSERT_EQUAL_STRING("Nettoyer la cuisine", m.tasks[0].text.c_str());
    TEST_ASSERT_EQUAL_STRING("2026-12-05", m.tasks[0].due.c_str());
    TEST_ASSERT_EQUAL_STRING("", m.tasks[1].due.c_str());            // null -> no due date
    TEST_ASSERT_EQUAL_STRING("", m.tasks[2].due.c_str());            // not an ISO date -> dropped, task kept
    TEST_ASSERT_FALSE(m.tasks[0].done);
    TEST_ASSERT_TRUE(md.find("- [ ] Nettoyer la cuisine (échéance 2026-12-05)") != std::string::npos);
    TEST_ASSERT_TRUE(md.find("- [ ] Sortir Lenny\n") != std::string::npos);
}

void test_response_without_taches_still_works_and_has_no_tasks() {
    NoteMeta m = sample();
    std::string md;
    TEST_ASSERT_TRUE(applyServerResponse(m, kGoodResponse, md));
    TEST_ASSERT_EQUAL_UINT(0, m.tasks.size());
    TEST_ASSERT_TRUE(md.find("Tâches") == std::string::npos);
}

void test_tasks_survive_json_roundtrip_and_appear_in_index() {
    NoteMeta m = sample();
    m.status = Status::Done;
    m.tasks = {{"Nettoyer la cuisine", "2026-12-05", true}, {"Sortir Lenny", "", false}};
    NoteMeta back;
    TEST_ASSERT_TRUE(metaFromJson(metaToJson(m), back));
    TEST_ASSERT_EQUAL_UINT(2, back.tasks.size());
    TEST_ASSERT_TRUE(back.tasks[0].done);
    TEST_ASSERT_EQUAL_STRING("2026-12-05", back.tasks[0].due.c_str());
    TEST_ASSERT_FALSE(back.tasks[1].done);
    JsonDocument doc;
    TEST_ASSERT_TRUE(deserializeJson(doc, buildIndexJson({m})) == DeserializationError::Ok);
    TEST_ASSERT_EQUAL_STRING("Sortir Lenny", doc[0]["tasks"][1]["text"].as<const char*>());
    TEST_ASSERT_TRUE(doc[0]["tasks"][0]["done"].as<bool>());
}

void test_old_meta_without_tasks_still_loads() {
    NoteMeta out;
    TEST_ASSERT_TRUE(metaFromJson("{\"id\":\"20261202T143205-ab12\",\"status\":\"done\",\"title\":\"T\"}", out));
    TEST_ASSERT_EQUAL_UINT(0, out.tasks.size());
}

void test_setTaskDone_toggles_and_rejects_bad_index() {
    NoteMeta m = sample();
    m.tasks = {{"A", "", false}, {"B", "", false}};
    TEST_ASSERT_TRUE(setTaskDone(m, 1, true));
    TEST_ASSERT_FALSE(m.tasks[0].done);
    TEST_ASSERT_TRUE(m.tasks[1].done);
    TEST_ASSERT_TRUE(setTaskDone(m, 1, false));
    TEST_ASSERT_FALSE(m.tasks[1].done);
    TEST_ASSERT_FALSE(setTaskDone(m, 2, true));
}

void test_worst_case_tasks_keep_meta_under_8kb() {
    std::string tasks = "[";
    for (int i = 0; i < 30; i++) {
        tasks += std::string(i ? "," : "") + "{\"texte\":\"" + std::string(500, 'x') + "\",\"echeance\":\"2026-12-05\"}";
    }
    tasks += "]";
    std::string json = "{\"id\":\"20261202T143205-ab12\",\"titre\":\"" + std::string(500, 't') + "\",\"resume\":\"" +
                       std::string(30000, 'r') + "\",\"texte\":\"t\",\"tags\":[],\"taches\":" + tasks + "}";
    NoteMeta m = sample();
    std::string md;
    TEST_ASSERT_TRUE(applyServerResponse(m, json, md));
    TEST_ASSERT_EQUAL_UINT(8, m.tasks.size());
    TEST_ASSERT_EQUAL_UINT(100, m.tasks[0].text.size());
    NoteMeta back;
    TEST_ASSERT_TRUE(metaFromJson(metaToJson(m), back));   // else the whole note vanishes from every list
}

static std::string responseWithRdv(const std::string& rdvJson) {
    return "{\"id\":\"20261202T143205-ab12\",\"titre\":\"Agenda\",\"resume\":\"R\",\"tags\":[],\"texte\":\"t\",\"rdv\":" +
           rdvJson + "}";
}

void test_appointments_need_a_valid_date_and_optional_valid_time() {
    NoteMeta m = sample();
    std::string md;
    TEST_ASSERT_TRUE(applyServerResponse(m, responseWithRdv(
        "[{\"texte\":\"Dentiste\",\"date\":\"2026-12-09\",\"heure\":\"14:30\"},"
        "{\"texte\":\"Anniversaire de Lenny\",\"date\":\"2026-12-20\",\"heure\":null},"
        "{\"texte\":\"Heure absurde\",\"date\":\"2026-12-21\",\"heure\":\"25:99\"},"
        "{\"texte\":\"Sans date\",\"date\":\"bientot\",\"heure\":\"10:00\"},"
        "{\"texte\":\"\",\"date\":\"2026-12-22\"},"
        "{\"date\":\"2026-12-23\"}]"), md));
    TEST_ASSERT_EQUAL_UINT(3, m.events.size());                      // bad date, empty or missing text dropped
    TEST_ASSERT_EQUAL_STRING("Dentiste", m.events[0].text.c_str());
    TEST_ASSERT_EQUAL_STRING("2026-12-09", m.events[0].date.c_str());
    TEST_ASSERT_EQUAL_STRING("14:30", m.events[0].time.c_str());
    TEST_ASSERT_EQUAL_STRING("", m.events[1].time.c_str());          // null -> all day
    TEST_ASSERT_EQUAL_STRING("", m.events[2].time.c_str());          // invalid time dropped, event kept
    TEST_ASSERT_EQUAL_UINT(0, m.tasks.size());
    TEST_ASSERT_TRUE(md.find("## Rendez-vous") != std::string::npos);
    TEST_ASSERT_TRUE(md.find("- 2026-12-09 14:30 : Dentiste") != std::string::npos);
    TEST_ASSERT_TRUE(md.find("- 2026-12-20 : Anniversaire de Lenny") != std::string::npos);
}

void test_response_without_rdv_has_no_events_section() {
    NoteMeta m = sample();
    std::string md;
    TEST_ASSERT_TRUE(applyServerResponse(m, kGoodResponse, md));
    TEST_ASSERT_EQUAL_UINT(0, m.events.size());
    TEST_ASSERT_TRUE(md.find("Rendez-vous") == std::string::npos);
}

void test_events_survive_json_roundtrip_and_appear_in_index() {
    NoteMeta m = sample();
    m.status = Status::Done;
    m.events = {{"Dentiste", "2026-12-09", "14:30"}, {"Anniversaire", "2026-12-20", ""}};
    NoteMeta back;
    TEST_ASSERT_TRUE(metaFromJson(metaToJson(m), back));
    TEST_ASSERT_EQUAL_UINT(2, back.events.size());
    TEST_ASSERT_EQUAL_STRING("14:30", back.events[0].time.c_str());
    TEST_ASSERT_EQUAL_STRING("", back.events[1].time.c_str());
    JsonDocument doc;
    TEST_ASSERT_TRUE(deserializeJson(doc, buildIndexJson({m})) == DeserializationError::Ok);
    TEST_ASSERT_EQUAL_STRING("Anniversaire", doc[0]["events"][1]["text"].as<const char*>());
    TEST_ASSERT_EQUAL_STRING("2026-12-20", doc[0]["events"][1]["date"].as<const char*>());
}

void test_stored_event_with_forged_date_is_dropped_on_load() {
    NoteMeta out;
    TEST_ASSERT_TRUE(metaFromJson("{\"id\":\"20261202T143205-ab12\",\"status\":\"done\","
        "\"events\":[{\"text\":\"ok\",\"date\":\"2026-12-09\",\"time\":\"9:5\"},{\"text\":\"x\",\"date\":\"<b>\"}]}", out));
    TEST_ASSERT_EQUAL_UINT(1, out.events.size());
    TEST_ASSERT_EQUAL_STRING("", out.events[0].time.c_str());
}

void test_worst_case_tasks_and_events_keep_meta_under_8kb() {
    std::string tasks = "[", rdv = "[";
    for (int i = 0; i < 30; i++) {
        tasks += std::string(i ? "," : "") + "{\"texte\":\"" + std::string(500, 'x') + "\",\"echeance\":\"2026-12-05\"}";
        rdv += std::string(i ? "," : "") + "{\"texte\":\"" + std::string(500, 'y') + "\",\"date\":\"2026-12-05\",\"heure\":\"14:30\"}";
    }
    tasks += "]";
    rdv += "]";
    std::string json = "{\"id\":\"20261202T143205-ab12\",\"titre\":\"" + std::string(500, 't') + "\",\"resume\":\"" +
                       std::string(20000, 'r') + "\",\"texte\":\"t\",\"tags\":[],\"taches\":" + tasks + ",\"rdv\":" + rdv + "}";
    TEST_ASSERT_TRUE(json.size() < 64 * 1024);
    NoteMeta m = sample();
    std::string md;
    TEST_ASSERT_TRUE(applyServerResponse(m, json, md));
    TEST_ASSERT_EQUAL_UINT(8, m.tasks.size());
    TEST_ASSERT_EQUAL_UINT(8, m.events.size());
    TEST_ASSERT_EQUAL_UINT(100, m.events[0].text.size());
    NoteMeta back;
    TEST_ASSERT_TRUE(metaFromJson(metaToJson(m), back));   // else the whole note vanishes from every list
}

void test_tags_chosen_on_the_device_survive_the_server_answer() {
    NoteMeta m = sample();
    m.tags = {"travail", "App"};   // picked after the recording
    std::string md;
    TEST_ASSERT_TRUE(applyServerResponse(m, kGoodResponse, md));   // the server says "app", "idée"
    TEST_ASSERT_EQUAL_UINT(3, m.tags.size());
    TEST_ASSERT_EQUAL_STRING("travail", m.tags[0].c_str());
    TEST_ASSERT_EQUAL_STRING("App", m.tags[1].c_str());   // "app" is the same tag: not duplicated
    TEST_ASSERT_EQUAL_STRING("idée", m.tags[2].c_str());
    TEST_ASSERT_TRUE(md.find("#travail #App #idée") != std::string::npos);
}

void test_edit_rewrites_title_tags_and_tasks_around_the_transcription() {
    NoteMeta m;
    m.id = "20261202T143205-ab12";
    std::string md;
    TEST_ASSERT_TRUE(applyServerResponse(m, "{\"id\":\"20261202T143205-ab12\",\"titre\":\"Avant\",\"resume\":\"R\","
        "\"tags\":[\"a\"],\"taches\":[{\"texte\":\"Vieille\"}],\"texte\":\"Ce que j'ai dit\"}", md));
    NoteMeta before = m;
    TEST_ASSERT_TRUE(applyNoteEdit(m, "{\"title\":\"Apres\",\"tags\":[\"b\",\"\"],"
        "\"tasks\":[{\"text\":\"Neuve\",\"due\":\"demain\",\"done\":true},{\"text\":\"\"}]}"));
    TEST_ASSERT_EQUAL(1, (int)m.tags.size());
    TEST_ASSERT_EQUAL(1, (int)m.tasks.size());
    TEST_ASSERT_TRUE(m.tasks[0].done);
    TEST_ASSERT_EQUAL_STRING("", m.tasks[0].due.c_str());
    TEST_ASSERT_EQUAL_STRING("# Apres\n\nR\n\nCe que j'ai dit\n\n## Tâches\n- [ ] Neuve\n\n#b\n",
                             editedMarkdown(md, before, m).c_str());
}

void test_edit_refuses_pending_notes_and_empty_titles() {
    NoteMeta m;
    TEST_ASSERT_FALSE(applyNoteEdit(m, "{\"title\":\"x\",\"tags\":[],\"tasks\":[]}"));
    m.status = Status::Done;
    TEST_ASSERT_FALSE(applyNoteEdit(m, "{\"title\":\"  \",\"tags\":[],\"tasks\":[]}"));
    TEST_ASSERT_FALSE(applyNoteEdit(m, "{\"title\":\"x\"}"));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_edit_rewrites_title_tags_and_tasks_around_the_transcription);
    RUN_TEST(test_edit_refuses_pending_notes_and_empty_titles);
    RUN_TEST(test_appointments_need_a_valid_date_and_optional_valid_time);
    RUN_TEST(test_response_without_rdv_has_no_events_section);
    RUN_TEST(test_events_survive_json_roundtrip_and_appear_in_index);
    RUN_TEST(test_stored_event_with_forged_date_is_dropped_on_load);
    RUN_TEST(test_worst_case_tasks_and_events_keep_meta_under_8kb);
    RUN_TEST(test_tasks_are_parsed_with_valid_due_dates_only);
    RUN_TEST(test_response_without_taches_still_works_and_has_no_tasks);
    RUN_TEST(test_tasks_survive_json_roundtrip_and_appear_in_index);
    RUN_TEST(test_old_meta_without_tasks_still_loads);
    RUN_TEST(test_setTaskDone_toggles_and_rejects_bad_index);
    RUN_TEST(test_worst_case_tasks_keep_meta_under_8kb);
    RUN_TEST(test_json_roundtrip_keeps_fields_and_accents);
    RUN_TEST(test_metaFromJson_rejects_forged_id_and_oversized_input);
    RUN_TEST(test_valid_response_marks_done_and_builds_markdown);
    RUN_TEST(test_bad_responses_are_rejected_and_leave_meta_untouched);
    RUN_TEST(test_applying_same_response_twice_is_idempotent);
    RUN_TEST(test_oversized_server_fields_are_clamped_so_the_note_stays_readable);
    RUN_TEST(test_index_is_newest_first_and_has_no_full_text);
    RUN_TEST(test_tags_chosen_on_the_device_survive_the_server_answer);
    return UNITY_END();
}
