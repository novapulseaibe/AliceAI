#include "core/ids.h"
#include <cstdio>

static const time_t kMinValidEpoch = 1700000000;  // before this, the clock is considered unset

std::string makeNoteId(time_t now, uint32_t rnd) {
    char buf[32];
    if (now < kMinValidEpoch) {
        snprintf(buf, sizeof buf, "u%08x", (unsigned)rnd);
        return buf;
    }
    struct tm t;
    gmtime_r(&now, &t);
    snprintf(buf, sizeof buf, "%04d%02d%02dT%02d%02d%02d-%04x", t.tm_year + 1900, t.tm_mon + 1,
             t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec, (unsigned)(rnd & 0xFFFF));
    return buf;
}

std::string notePath(const std::string& id, const char* ext) {
    std::string dir = "/notes/unsorted/";
    if (!id.empty() && id[0] != 'u' && id.size() >= 6) {
        dir = "/notes/" + id.substr(0, 4) + "/" + id.substr(4, 2) + "/";
    }
    return dir + id + "." + ext;
}

bool isValidNoteId(const std::string& id) {
    if (id.empty() || id.size() > 40) return false;
    for (char c : id) {
        bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || c == 'T' || c == '-' || c == 'u';
        if (!ok) return false;
    }
    return true;
}
