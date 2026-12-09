#include "core/rtc.h"

static bool bcdOk(uint8_t b) { return (b & 0x0F) <= 9 && (b >> 4) <= 9; }
static uint8_t fromBcd(uint8_t b) { return (uint8_t)((b >> 4) * 10 + (b & 0x0F)); }
static uint8_t toBcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

// Days since 1970-01-01 for a proleptic Gregorian date (Howard Hinnant's algorithm); no timegm() on newlib.
static int64_t daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (int64_t)era * 146097 + (int64_t)doe - 719468;
}

bool rtcDecode(const uint8_t r[7], time_t& out) {
    if (r[0] & 0x80) return false;
    uint8_t s = r[0] & 0x7F, mi = r[1] & 0x7F, h = r[2] & 0x3F, d = r[3] & 0x3F, mo = r[5] & 0x1F, y = r[6];
    if (!bcdOk(s) || !bcdOk(mi) || !bcdOk(h) || !bcdOk(d) || !bcdOk(mo) || !bcdOk(y)) return false;
    uint8_t sec = fromBcd(s), min = fromBcd(mi), hour = fromBcd(h), day = fromBcd(d), mon = fromBcd(mo);
    if (sec > 59 || min > 59 || hour > 23 || day < 1 || day > 31 || mon < 1 || mon > 12) return false;
    int64_t days = daysFromCivil(2000 + fromBcd(y), mon, day);
    out = (time_t)(days * 86400 + hour * 3600 + min * 60 + sec);
    return true;
}

void rtcEncode(time_t utc, uint8_t r[7]) {
    int64_t t = utc;
    int64_t days = t / 86400;
    int64_t rem = t % 86400;
    // civil-from-days (inverse of the above)
    int64_t z = days + 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y = (int64_t)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned d = doy - (153 * mp + 2) / 5 + 1;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;
    y += (m <= 2);
    unsigned wday = (unsigned)((days % 7 + 11) % 7);  // 1970-01-01 was a Thursday (4)
    r[0] = toBcd((uint8_t)(rem % 60));
    r[1] = toBcd((uint8_t)((rem / 60) % 60));
    r[2] = toBcd((uint8_t)(rem / 3600));
    r[3] = toBcd((uint8_t)d);
    r[4] = (uint8_t)wday;
    r[5] = toBcd((uint8_t)m);
    r[6] = toBcd((uint8_t)(y % 100));
}
