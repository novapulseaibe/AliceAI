#include "core/battery.h"

struct Point { uint16_t mv; uint8_t pct; };
static const Point kCurve[] = {
    {3300, 0}, {3500, 5}, {3600, 15}, {3700, 30}, {3800, 50}, {3900, 70}, {4050, 90}, {4200, 100},
};
static const int kN = sizeof kCurve / sizeof kCurve[0];

uint8_t batteryPercent(uint16_t mv) {
    if (mv <= kCurve[0].mv) return 0;
    if (mv >= kCurve[kN - 1].mv) return 100;
    for (int i = 1; i < kN; i++) {
        if (mv <= kCurve[i].mv) {
            const Point& a = kCurve[i - 1];
            const Point& b = kCurve[i];
            return a.pct + (uint32_t)(mv - a.mv) * (b.pct - a.pct) / (b.mv - a.mv);
        }
    }
    return 100;
}
