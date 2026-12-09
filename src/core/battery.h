#pragma once
#include <cstdint>

// Single-cell LiPo voltage (mV) to 0..100 %. The curve is a starting point, tune on the real battery.
uint8_t batteryPercent(uint16_t millivolts);
