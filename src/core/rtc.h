#pragma once
#include <cstdint>
#include <ctime>

// PCF85063 time registers 0x04..0x0A as a 7-byte block: seconds (bit 7 = oscillator-stop flag), minutes,
// hours (24 h), day, weekday, month, year (BCD, 20yy). The RTC keeps UTC.

// False when the oscillator-stop flag is set or a field is not valid BCD / in range; `out` is untouched then.
bool rtcDecode(const uint8_t regs[7], time_t& out);
void rtcEncode(time_t utc, uint8_t regs[7]);
