#include <unity.h>
#include <string>
#include <vector>
#include <ArduinoJson.h>
#include "core/agenda.h"

void setUp() {}
void tearDown() {}

static const char* kParis = "CET-1CEST,M3.5.0,M10.5.0/3";

static NoteMeta note(const char* id, std::vector<Appointment> ev, Status st = Status::Done) {
    NoteMeta m;
    m.id = id;
    m.status = st;
    m.events = std::move(ev);
    return m;
}

void test_window_is_today_plus_30_days_in_local_time() {
    // 2026-12-13 23:30 UTC is already 2026-12-14 in Paris
    AgendaWindow w = agendaWindow(1797204600, kParis);
    TEST_ASSERT_EQUAL_STRING("2026-12-14", w.from.c_str());
    TEST_ASSERT_EQUAL_STRING("2027-01-13", w.to.c_str());
    // the TZ of the process is restored: a second call gives the same answer
    TEST_ASSERT_EQUAL_STRING("2026-12-14", agendaWindow(1797204600, kParis).from.c_str());
}

void test_request_has_only_done_notes_in_the_window_with_keys_and_no_description() {
    AgendaWindow w{"2026-12-13", "2027-01-12"};
    std::vector<NoteMeta> notes = {
        note("20261213T090000-ab12", {{"Dentiste", "2026-12-20", "14:30", ""}, {"Hors fenêtre", "2027-02-01", "", ""}, {"Léa", "2026-12-21", "", "g9"}}),
        note("20261214T090000-cd34", {{"Pas encore traité", "2026-12-22", "", ""}}, Status::Pending)};
    notes[0].summary = "ne doit jamais partir";
    JsonDocument d;
    std::string body = buildAgendaRequest(notes, w);
    TEST_ASSERT_TRUE(deserializeJson(d, body) == DeserializationError::Ok);
    JsonArray ev = d["events"];
    TEST_ASSERT_EQUAL_UINT(2, ev.size());
    TEST_ASSERT_EQUAL_STRING("20261213T090000-ab12.0", ev[0]["key"].as<const char*>());
    TEST_ASSERT_EQUAL_STRING("14:30", ev[0]["heure"].as<const char*>());
    TEST_ASSERT_EQUAL_STRING("20261213T090000-ab12.2", ev[1]["key"].as<const char*>());   // index in the note, not in the request
    TEST_ASSERT_TRUE(ev[1]["heure"].isNull());
    TEST_ASSERT_EQUAL_STRING("g9", ev[1]["gid"].as<const char*>());
    TEST_ASSERT_TRUE(body.find("ne doit jamais") == std::string::npos);
}

void test_links_updates_and_gone_are_applied_and_only_touched_notes_are_listed() {
    std::vector<NoteMeta> notes = {
        note("n1", {{"A", "2026-12-20", "14:30", ""}, {"B", "2026-12-21", "", "gB"}, {"C", "2026-12-22", "", "gC"}}),
        note("n2", {{"Z", "2026-12-23", "", "gZ"}})};
    AgendaResult r;
    TEST_ASSERT_TRUE(applyAgendaResponse(notes,
        "{\"links\":[{\"key\":\"n1.0\",\"gid\":\"gA\"}],"
        "\"updates\":[{\"key\":\"n1.2\",\"titre\":\"C déplacé\",\"date\":\"2027-02-01\",\"heure\":\"09:00\"}],"
        "\"gone\":[\"n1.1\"],"
        "\"inbound\":[{\"gid\":\"f1\",\"titre\":\"Réunion\",\"date\":\"2026-12-15\",\"heure\":\"09:00\"},{\"gid\":\"f2\",\"titre\":\"Vacances\",\"date\":\"2026-12-16\",\"heure\":null}]}",
        r));
    TEST_ASSERT_EQUAL_UINT(2, notes[0].events.size());   // B is gone, indexes did not confuse the update of C
    TEST_ASSERT_EQUAL_STRING("gA", notes[0].events[0].gid.c_str());
    TEST_ASSERT_EQUAL_STRING("C déplacé", notes[0].events[1].text.c_str());
    TEST_ASSERT_EQUAL_STRING("2027-02-01", notes[0].events[1].date.c_str());
    TEST_ASSERT_EQUAL_STRING("09:00", notes[0].events[1].time.c_str());
    TEST_ASSERT_EQUAL_STRING("gC", notes[0].events[1].gid.c_str());
    TEST_ASSERT_EQUAL_UINT(1, r.changedNotes.size());
    TEST_ASSERT_EQUAL_STRING("n1", r.changedNotes[0].c_str());
    TEST_ASSERT_EQUAL_UINT(2, r.inbound.size());
    TEST_ASSERT_EQUAL_STRING("09:00", r.inbound[0].time.c_str());
    TEST_ASSERT_EQUAL_STRING("", r.inbound[1].time.c_str());   // all day
}

void test_two_gone_in_one_note_and_unknown_or_forged_entries_are_safe() {
    std::vector<NoteMeta> notes = {note("n1", {{"A", "2026-12-20", "", "a"}, {"B", "2026-12-21", "", "b"}, {"C", "2026-12-22", "", "c"}})};
    AgendaResult r;
    TEST_ASSERT_TRUE(applyAgendaResponse(notes,
        "{\"gone\":[\"n1.0\",\"n1.2\",\"n1.2\",\"n1.9\",\"nope.0\",\"n1\",\"n1.x\",7],"
        "\"updates\":[{\"key\":\"n1.1\",\"titre\":\"B2\",\"date\":\"demain\",\"heure\":null},{\"key\":\"n1.1\",\"titre\":\"\",\"date\":\"2026-12-21\"}],"
        "\"links\":[{\"key\":\"n1.1\",\"gid\":\"\"}],"
        "\"inbound\":[{\"gid\":\"\",\"titre\":\"x\",\"date\":\"2026-12-15\"},{\"gid\":\"f\",\"titre\":\"x\",\"date\":\"15/12\"},{\"gid\":\"f\",\"titre\":\"ok\",\"date\":\"2026-12-15\",\"heure\":\"25:00\"}]}", r));
    TEST_ASSERT_EQUAL_UINT(1, notes[0].events.size());
    TEST_ASSERT_EQUAL_STRING("B", notes[0].events[0].text.c_str());   // bad updates ignored, B untouched
    TEST_ASSERT_EQUAL_STRING("b", notes[0].events[0].gid.c_str());
    TEST_ASSERT_EQUAL_UINT(1, r.inbound.size());
    TEST_ASSERT_EQUAL_STRING("", r.inbound[0].time.c_str());   // forged hour dropped, event kept as all day
}

void test_garbage_reply_is_refused_and_changes_nothing() {
    std::vector<NoteMeta> notes = {note("n1", {{"A", "2026-12-20", "", ""}})};
    AgendaResult r;
    TEST_ASSERT_FALSE(applyAgendaResponse(notes, "", r));
    TEST_ASSERT_FALSE(applyAgendaResponse(notes, "pas du json", r));
    TEST_ASSERT_FALSE(applyAgendaResponse(notes, "[1,2]", r));
    TEST_ASSERT_EQUAL_UINT(1, notes[0].events.size());
    TEST_ASSERT_TRUE(r.changedNotes.empty());
}

void test_inbound_is_capped_and_store_json_roundtrips() {
    std::string big = "{\"inbound\":[";
    for (int i = 0; i < 150; i++) big += std::string(i ? "," : "") + "{\"gid\":\"g" + std::to_string(i) + "\",\"titre\":\"e\",\"date\":\"2026-12-15\"}";
    std::vector<NoteMeta> none;
    AgendaResult r;
    TEST_ASSERT_TRUE(applyAgendaResponse(none, big + "]}", r));
    TEST_ASSERT_EQUAL_UINT(kAgendaMaxInbound, r.inbound.size());
    JsonDocument d;
    TEST_ASSERT_TRUE(deserializeJson(d, agendaStoreToJson({"2026-12-13", "2027-01-12"}, 1797000000, r.inbound)) == DeserializationError::Ok);
    TEST_ASSERT_EQUAL_UINT(kAgendaMaxInbound, d["items"].size());
    TEST_ASSERT_EQUAL_STRING("g0", d["items"][0]["gid"].as<const char*>());
    TEST_ASSERT_EQUAL_STRING("2027-01-12", d["to"].as<const char*>());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_window_is_today_plus_30_days_in_local_time);
    RUN_TEST(test_request_has_only_done_notes_in_the_window_with_keys_and_no_description);
    RUN_TEST(test_links_updates_and_gone_are_applied_and_only_touched_notes_are_listed);
    RUN_TEST(test_two_gone_in_one_note_and_unknown_or_forged_entries_are_safe);
    RUN_TEST(test_garbage_reply_is_refused_and_changes_nothing);
    RUN_TEST(test_inbound_is_capped_and_store_json_roundtrips);
    return UNITY_END();
}
