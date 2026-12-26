#include "core/meta.h"
#include <algorithm>
#include <ArduinoJson.h>
#include "core/ids.h"
#include "core/tags.h"

static const size_t kMaxMetaBytes = 8 * 1024;
static const size_t kMaxTasks = 8, kMaxTaskText = 100, kMaxGid = 80;
static const size_t kMaxResponseBytes = 64 * 1024;  // ~10 min of speech is ~10 KB of text

static void fillCommon(JsonObject o, const NoteMeta& m) {
    o["id"] = m.id;
    o["recorded_at"] = (int64_t)m.recordedAt;
    o["duration_ms"] = m.durationMs;
    o["status"] = m.status == Status::Done ? "done" : "pending";
    o["title"] = m.title;
    o["summary"] = m.summary;
    JsonArray tags = o["tags"].to<JsonArray>();
    for (const auto& t : m.tags) tags.add(t);
    JsonArray tasks = o["tasks"].to<JsonArray>();
    for (const auto& t : m.tasks) {
        JsonObject to = tasks.add<JsonObject>();
        to["text"] = t.text;
        to["due"] = t.due;
        to["done"] = t.done;
    }
    JsonArray events = o["events"].to<JsonArray>();
    for (const auto& e : m.events) {
        JsonObject eo = events.add<JsonObject>();
        eo["text"] = e.text;
        eo["date"] = e.date;
        eo["time"] = e.time;
        eo["gid"] = e.gid;
    }
}

// "YYYY-MM-DD" shape only (the server model is asked for it, but its output is untrusted).
bool isIsoDate(const std::string& s) {
    if (s.size() != 10) return false;
    for (size_t i = 0; i < 10; i++) {
        if (i == 4 || i == 7) { if (s[i] != '-') return false; }
        else if (s[i] < '0' || s[i] > '9') return false;
    }
    return true;
}

bool isHhMm(const std::string& s) {
    if (s.size() != 5 || s[2] != ':') return false;
    for (size_t i : {0, 1, 3, 4}) if (s[i] < '0' || s[i] > '9') return false;
    return (s[0] - '0') * 10 + (s[1] - '0') < 24 && (s[3] - '0') * 10 + (s[4] - '0') < 60;
}

bool setTaskDone(NoteMeta& m, size_t index, bool done) {
    if (index >= m.tasks.size()) return false;
    m.tasks[index].done = done;
    return true;
}

std::string metaToJson(const NoteMeta& m) {
    JsonDocument doc;
    JsonObject o = doc.to<JsonObject>();
    fillCommon(o, m);
    o["attempts"] = m.attempts;
    std::string out;
    serializeJson(doc, out);
    return out;
}

bool metaFromJson(const std::string& json, NoteMeta& out) {
    if (json.size() > kMaxMetaBytes) return false;
    JsonDocument doc;
    if (deserializeJson(doc, json) != DeserializationError::Ok) return false;
    if (!doc["id"].is<const char*>()) return false;
    NoteMeta m;
    m.id = doc["id"].as<const char*>();
    if (!isValidNoteId(m.id)) return false;
    std::string st = doc["status"] | "";
    if (st == "done") m.status = Status::Done;
    else if (st == "pending") m.status = Status::Pending;
    else return false;
    m.recordedAt = (time_t)(doc["recorded_at"] | (int64_t)0);
    m.durationMs = doc["duration_ms"] | 0u;
    m.attempts = (uint8_t)(doc["attempts"] | 0);
    m.title = doc["title"] | "";
    m.summary = doc["summary"] | "";
    for (JsonVariant t : doc["tags"].as<JsonArray>()) m.tags.push_back(t.as<const char*>() ? t.as<const char*>() : "");
    for (JsonVariant t : doc["tasks"].as<JsonArray>()) {
        if (m.tasks.size() >= kMaxTasks) break;
        std::string due = t["due"] | "";
        m.tasks.push_back({t["text"] | "", isIsoDate(due) ? due : "", t["done"] | false});
    }
    for (JsonVariant e : doc["events"].as<JsonArray>()) {
        if (m.events.size() >= kMaxTasks) break;
        std::string date = e["date"] | "", time = e["time"] | "";
        std::string gid = e["gid"] | "";
        if (isIsoDate(date)) m.events.push_back({e["text"] | "", date, isHhMm(time) ? time : "", gid.size() <= kMaxGid ? gid : ""});
    }
    out = m;
    return true;
}

// Cut at `max` bytes without splitting a UTF-8 character.
std::string clampUtf8(std::string s, size_t max) {
    if (s.size() <= max) return s;
    size_t cut = max;
    while (cut > 0 && ((unsigned char)s[cut] & 0xC0) == 0x80) cut--;
    s.resize(cut);
    return s;
}

// Server text is untrusted and unbounded: clamp so the meta stays far below the 8 KB limit metaFromJson enforces,
// otherwise the note would be silently dropped from every list.
static const size_t kMaxTitle = 120, kMaxSummary = 2048, kMaxTags = 10, kMaxTag = 40;

static std::string mdHead(const NoteMeta& m) {
    return "# " + m.title + "\n\n" + (m.summary.empty() ? "" : m.summary + "\n\n");
}

static std::string mdTail(const NoteMeta& m) {
    std::string md;
    if (!m.tasks.empty()) {
        md += "\n## Tâches\n";
        for (const auto& t : m.tasks) md += "- [ ] " + t.text + (t.due.empty() ? "" : " (échéance " + t.due + ")") + "\n";
    }
    if (!m.events.empty()) {
        md += "\n## Rendez-vous\n";
        for (const auto& e : m.events) md += "- " + e.date + (e.time.empty() ? "" : " " + e.time) + " : " + e.text + "\n";
    }
    if (!m.tags.empty()) {
        md += "\n";
        for (size_t i = 0; i < m.tags.size(); i++) md += (i ? " #" : "#") + m.tags[i];
        md += "\n";
    }
    return md;
}

bool applyNoteEdit(NoteMeta& m, const std::string& json) {
    if (m.status != Status::Done || json.size() > kMaxMetaBytes) return false;
    JsonDocument doc;
    if (deserializeJson(doc, json) != DeserializationError::Ok) return false;
    if (!doc["title"].is<const char*>() || !doc["tags"].is<JsonArray>() || !doc["tasks"].is<JsonArray>()) return false;
    NoteMeta next = m;
    next.title = clampUtf8(doc["title"].as<const char*>(), kMaxTitle);
    if (next.title.find_first_not_of(" \t\r\n") == std::string::npos) return false;
    for (char& ch : next.title) if (ch == '\n' || ch == '\r') ch = ' ';   // one "# title" line in the .md
    std::vector<std::string> tags;
    for (JsonVariant t : doc["tags"].as<JsonArray>())
        if (t.is<const char*>() && t.as<const char*>()[0]) tags.push_back(clampUtf8(t.as<const char*>(), kMaxTag));
    next.tags = mergeTags({}, tags, kMaxTags);
    next.tasks.clear();
    for (JsonVariant t : doc["tasks"].as<JsonArray>()) {
        if (next.tasks.size() >= kMaxTasks) break;
        std::string text = clampUtf8(t["text"] | "", kMaxTaskText), due = t["due"] | "";
        if (!text.empty()) next.tasks.push_back({text, isIsoDate(due) ? due : "", t["done"] | false});
    }
    m = next;
    return true;
}

std::string editedMarkdown(const std::string& md, const NoteMeta& before, const NoteMeta& after) {
    const std::string head = mdHead(before), tail = mdTail(before);
    if (md.size() >= head.size() + tail.size() && md.compare(0, head.size(), head) == 0 &&
        md.compare(md.size() - tail.size(), tail.size(), tail) == 0)
        return mdHead(after) + md.substr(head.size(), md.size() - head.size() - tail.size()) + mdTail(after);
    size_t eol = md.find('\n');
    if (md.compare(0, 2, "# ") != 0 || eol == std::string::npos) return md;
    return "# " + after.title + md.substr(eol);
}

bool applyServerResponse(NoteMeta& m, const std::string& json, std::string& markdownOut) {
    if (json.empty() || json.size() > kMaxResponseBytes) return false;
    JsonDocument doc;
    if (deserializeJson(doc, json) != DeserializationError::Ok) return false;
    if (!doc["id"].is<const char*>() || m.id != doc["id"].as<const char*>()) return false;
    if (!doc["titre"].is<const char*>() || std::string(doc["titre"].as<const char*>()).empty()) return false;
    if (!doc["texte"].is<const char*>()) return false;

    NoteMeta next = m;
    next.title = clampUtf8(doc["titre"].as<const char*>(), kMaxTitle);
    next.summary = clampUtf8(doc["resume"] | "", kMaxSummary);
    std::vector<std::string> serverTags;
    for (JsonVariant t : doc["tags"].as<JsonArray>()) {
        if (t.is<const char*>() && serverTags.size() < kMaxTags) serverTags.push_back(clampUtf8(t.as<const char*>(), kMaxTag));
    }
    next.tags = mergeTags(m.tags, serverTags, kMaxTags);   // tags picked on the device come first and are kept
    next.tasks.clear();
    for (JsonVariant t : doc["taches"].as<JsonArray>()) {
        if (next.tasks.size() >= kMaxTasks) break;
        std::string text = clampUtf8(t["texte"] | "", kMaxTaskText);
        if (text.empty()) continue;
        std::string due = t["echeance"] | "";
        next.tasks.push_back({text, isIsoDate(due) ? due : "", false});
    }
    next.events.clear();
    for (JsonVariant e : doc["rdv"].as<JsonArray>()) {
        if (next.events.size() >= kMaxTasks) break;
        std::string text = clampUtf8(e["texte"] | "", kMaxTaskText), date = e["date"] | "", time = e["heure"] | "";
        if (text.empty() || !isIsoDate(date)) continue;
        next.events.push_back({text, date, isHhMm(time) ? time : "", ""});
    }
    next.status = Status::Done;

    std::string md = mdHead(next) + std::string(doc["texte"].as<const char*>()) + "\n" + mdTail(next);
    m = next;
    markdownOut = md;
    return true;
}

std::string buildIndexJson(std::vector<NoteMeta> notes) {
    std::stable_sort(notes.begin(), notes.end(), [](const NoteMeta& a, const NoteMeta& b) {
        if (a.recordedAt != b.recordedAt) return a.recordedAt > b.recordedAt;
        return a.id > b.id;
    });
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (const auto& n : notes) fillCommon(arr.add<JsonObject>(), n);
    std::string out;
    serializeJson(doc, out);
    return out;
}
