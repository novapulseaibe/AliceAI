#include "core/fmt_fr.h"
#include <cstdio>
#include <cstdlib>

static const char* kMonths[12] = {"JAN", "FÉV", "MARS", "AVR", "MAI", "JUIN",
                                  "JUIL", "AOÛT", "SEPT", "OCT", "NOV", "DÉC"};

std::string dateFr(time_t t, const char* tz) {
    const char* old = getenv("TZ");
    std::string saved = old ? old : "";
    bool had = old != nullptr;
    setenv("TZ", tz, 1);
    tzset();
    struct tm lt;
    localtime_r(&t, &lt);
    if (had) setenv("TZ", saved.c_str(), 1); else unsetenv("TZ");
    tzset();
    char buf[24];
    snprintf(buf, sizeof buf, "%02d %s", lt.tm_mday, kMonths[lt.tm_mon]);
    return buf;
}
