#pragma once
#include <cstdint>

uint16_t batteryMillivolts();   // pack voltage, 8-sample average through the /2 divider; ~0 with no battery fitted
bool batteryLow();              // true only for a real reading below 15 % (no battery / USB-only reads as "not low")
// Light sleep, RAM and e-paper image kept. Returns true on a touch (FT6336 INT) or the BOOT button, false when
// `timerSec` elapsed first.
bool sleepUntilWake(uint32_t timerSec);
void sleepUntilBothButtons();   // light sleep that only a quick press of BOTH side buttons ends (touch is ignored)
constexpr uint32_t idleTimeoutMs() { return 60 * 1000; }   // no activity this long on a non-recording screen: sleep
