#include "core/tags.h"
#include <ArduinoJson.h>

static std::string lowerAscii(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return s;
}

static bool hasTag(const std::vector<std::string>& v, const std::string& t) {
    std::string k = lowerAscii(t);
    for (const auto& x : v) if (lowerAscii(x) == k) return true;
    return false;
}

static std::string cleanTag(const std::string& in) {
    std::string s;
    for (unsigned char c : in) if (c >= 0x20 && c != 0x7F) s += (char)c;   // keeps UTF-8 bytes, drops \t \n etc.
    size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
    if (a == std::string::npos) return "";
    s = s.substr(a, b - a + 1);
    size_t chars = 0;
    for (size_t i = 0; i < s.size(); i++) {
        if (((unsigned char)s[i] & 0xC0) != 0x80 && ++chars > kMaxTagLen) {
            s.resize(i);
            break;
        }
    }
    size_t e = s.find_last_not_of(' ');   // a cut can leave a trailing space
    return e == std::string::npos ? "" : s.substr(0, e + 1);
}

std::vector<std::string> sanitizeTagList(const std::vector<std::string>& in) {
    std::vector<std::string> out;
    for (const auto& raw : in) {
        std::string t = cleanTag(raw);
        if (!t.empty() && !hasTag(out, t) && out.size() < kMaxTagList) out.push_back(t);
    }
    return out;
}

bool tagListFromJson(const std::string& json, std::vector<std::string>& out) {
    if (json.size() > 4096) return false;
    JsonDocument doc;
    if (deserializeJson(doc, json) != DeserializationError::Ok || !doc["tags"].is<JsonArray>()) return false;
    std::vector<std::string> raw;
    for (JsonVariant t : doc["tags"].as<JsonArray>()) if (t.is<const char*>()) raw.push_back(t.as<const char*>());
    out = sanitizeTagList(raw);
    return true;
}

std::string tagListToJson(const std::vector<std::string>& tags) {
    JsonDocument doc;
    JsonArray a = doc["tags"].to<JsonArray>();
    for (const auto& t : tags) a.add(t);
    std::string s;
    serializeJson(doc, s);
    return s;
}

std::vector<std::string> mergeTags(const std::vector<std::string>& first, const std::vector<std::string>& more, size_t max) {
    std::vector<std::string> out;
    for (const auto* list : {&first, &more}) {
        for (const auto& t : *list) if (out.size() < max && !hasTag(out, t)) out.push_back(t);
    }
    return out;
}

TagPicker::TagPicker(std::vector<std::string> tags) : tags_(std::move(tags)), checked_(tags_.size(), false) {}

void TagPicker::next() { cursor_ = (cursor_ + 1) % rows(); }
void TagPicker::prev() { cursor_ = (cursor_ + rows() - 1) % rows(); }

bool TagPicker::press() {
    if (onValidateRow()) return true;
    checked_[cursor_] = !checked_[cursor_];
    return false;
}

std::vector<std::string> TagPicker::selected() const {
    std::vector<std::string> out;
    for (size_t i = 0; i < tags_.size(); i++) if (checked_[i]) out.push_back(tags_[i]);
    return out;
}
