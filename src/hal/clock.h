#pragma once
#include <ctime>

// UTC wall clock: PCF85063 RTC at boot, NTP after each Wi-Fi connection (which also corrects the RTC).
void clockInit(const char* tz);     // load RTC into the system clock, apply the POSIX timezone
time_t clockNow();                  // UTC epoch, or 0 while the clock has never been set
bool clockSyncNtp();                // needs Wi-Fi; true once the system clock is valid; writes the RTC
