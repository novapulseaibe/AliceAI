#include "core/agenda.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ArduinoJson.h>

static const size_t kMaxText = 100, kMaxGid = 80, kMaxReply = 64 * 1024;

AgendaWindow agendaWindow(time_t now, const char* tz) {
    const char* old = getenv("TZ");
    std::string saved = old ? old : "";
    setenv("TZ", tz, 1);
    tzset();
    struct tm a, b;
    localtime_r(&now, &a);
    b = a;
    b.tm_hour = 12;        // noon: a DST change can never move the result to another day
    b.tm_min = b.tm_sec = 0;
    b.tm_mday += kAgendaDays;
    b.tm_isdst = -1;
    mktime(&b);            // normalizes month and year overflow
    if (old) setenv("TZ", saved.c_str(), 1); else unsetenv("TZ");
    tzset();
    char f[12], t[12];
    snprintf(f, sizeof f, "%04d-%02d-%02d", a.tm_year + 1900, a.tm_mon + 1, a.tm_mday);
    snprintf(t, sizeof t, "%04d-%02d-%02d", b.tm_year + 1900, b.tm_mon + 1, b.tm_mday);
    return {f, t};
}

static std::string keyOf(const NoteMeta& n, size_t i) { return n.id + "." + std::to_string(i); }

std::string buildAgendaRequest(const std::vector<NoteMeta>& notes, const AgendaWindow& w) {
    JsonDocument doc;
    doc["from"] = w.from;
    doc["to"] = w.to;
    JsonArray ev = doc["events"].to<JsonArray>();
    for (const auto& n : notes) {
        if (n.status != Status::Done) continue;
        for (size_t i = 0; i < n.events.size() && ev.size() < kAgendaMaxEvents; i++) {
            const Appointment& e = n.events[i];
            if (e.date < w.from || e.date > w.to) continue;   // ISO dates compare as strings
            JsonObject o = ev.add<JsonObject>();
            o["key"] = keyOf(n, i);
            o["titre"] = e.text;
            o["date"] = e.date;
            if (e.time.empty()) o["heure"] = nullptr; else o["heure"] = e.time;
            o["gid"] = e.gid;
        }
    }
    std::string out;
    serializeJson(doc, out);
    return out;
}

bool applyAgendaResponse(std::vector<NoteMeta>& notes, const std::string& json, AgendaResult& out) {
    if (json.empty() || json.size() > kMaxReply) return false;
    JsonDocument doc;
    if (deserializeJson(doc, json) != DeserializationError::Ok || !doc.is<JsonObject>()) return false;

    auto find = [&](const std::string& key, size_t& ni, size_t& ei) {
        size_t dot = key.rfind('.');
        if (dot == std::string::npos) return false;
        std::string id = key.substr(0, dot);
        char* end = nullptr;
        unsigned long idx = strtoul(key.c_str() + dot + 1, &end, 10);
        if (*end) return false;
        for (size_t i = 0; i < notes.size(); i++)
            if (notes[i].id == id && idx < notes[i].events.size()) { ni = i; ei = idx; return true; }
        return false;
    };
    auto touch = [&](size_t ni) {
        if (std::find(out.changedNotes.begin(), out.changedNotes.end(), notes[ni].id) == out.changedNotes.end())
            out.changedNotes.push_back(notes[ni].id);
    };

    for (JsonVariant l : doc["links"].as<JsonArray>()) {
        std::string gid = l["gid"] | "";
        size_t ni, ei;
        if (gid.empty() || gid.size() > kMaxGid || !find(l["key"] | "", ni, ei)) continue;
        notes[ni].events[ei].gid = gid;
        touch(ni);
    }
    for (JsonVariant u : doc["updates"].as<JsonArray>()) {
        std::string text = clampUtf8(u["titre"] | "", kMaxText), date = u["date"] | "", time = u["heure"] | "";
        size_t ni, ei;
        if (text.empty() || !isIsoDate(date) || !find(u["key"] | "", ni, ei)) continue;
        Appointment& e = notes[ni].events[ei];
        e.text = text;
        e.date = date;
        e.time = isHhMm(time) ? time : "";
        touch(ni);
    }
    // Erase last index first, so the indexes of the other entries of the same note stay valid.
    std::vector<std::pair<size_t, size_t>> gone;
    for (JsonVariant g : doc["gone"].as<JsonArray>()) {
        size_t ni, ei;
        if (find(g.as<const char*>() ? g.as<const char*>() : "", ni, ei)) gone.push_back({ni, ei});
    }
    std::sort(gone.begin(), gone.end(), [](auto& a, auto& b) { return a > b; });
    gone.erase(std::unique(gone.begin(), gone.end()), gone.end());
    for (auto& g : gone) {
        notes[g.first].events.erase(notes[g.first].events.begin() + g.second);
        touch(g.first);
    }
    out.inbound.clear();
    for (JsonVariant v : doc["inbound"].as<JsonArray>()) {
        if (out.inbound.size() >= kAgendaMaxInbound) break;
        std::string gid = v["gid"] | "", text = clampUtf8(v["titre"] | "", kMaxText), date = v["date"] | "", time = v["heure"] | "";
        if (gid.empty() || gid.size() > kMaxGid || text.empty() || !isIsoDate(date)) continue;
        out.inbound.push_back({gid, text, date, isHhMm(time) ? time : ""});
    }
    return true;
}

std::string agendaStoreToJson(const AgendaWindow& w, time_t syncedAt, const std::vector<AgendaItem>& items) {
    JsonDocument doc;
    doc["from"] = w.from;
    doc["to"] = w.to;
    doc["synced"] = (int64_t)syncedAt;
    JsonArray arr = doc["items"].to<JsonArray>();
    for (const auto& it : items) {
        JsonObject o = arr.add<JsonObject>();
        o["gid"] = it.gid;
        o["text"] = it.text;
        o["date"] = it.date;
        o["time"] = it.time;
    }
    std::string out;
    serializeJson(doc, out);
    return out;
}

std::vector<AgendaItem> agendaItemsFromStore(const std::string& json) {
    std::vector<AgendaItem> out;
    JsonDocument doc;
    if (deserializeJson(doc, json) != DeserializationError::Ok) return out;
    for (JsonVariant v : doc["items"].as<JsonArray>()) {
        std::string date = v["date"] | "";
        if (isIsoDate(date)) out.push_back({v["gid"] | "", v["text"] | "", date, v["time"] | ""});
    }
    return out;
}
