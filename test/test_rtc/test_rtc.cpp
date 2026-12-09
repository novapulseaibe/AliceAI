#include <unity.h>
#include <cstdint>
#include <cstring>
#include "core/rtc.h"

void setUp() {}
void tearDown() {}

void test_encode_known_time_to_bcd_registers() {
    uint8_t r[7];
    rtcEncode(1796212800, r);  // 2026-12-02 12:00:00 UTC, a Wednesday
    TEST_ASSERT_EQUAL_HEX8(0x00, r[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00, r[1]);
    TEST_ASSERT_EQUAL_HEX8(0x12, r[2]);
    TEST_ASSERT_EQUAL_HEX8(0x02, r[3]);
    TEST_ASSERT_EQUAL_HEX8(0x03, r[4]);
    TEST_ASSERT_EQUAL_HEX8(0x12, r[5]);
    TEST_ASSERT_EQUAL_HEX8(0x26, r[6]);
}

void test_decode_roundtrip_including_leap_day() {
    time_t samples[] = {1796212800, 1709208000 /*2024-02-29 12:00*/, 1835438399 /*2028-02-29 11:59:59*/, 1767225600};
    for (time_t t : samples) {
        uint8_t r[7];
        rtcEncode(t, r);
        time_t back = 0;
        TEST_ASSERT_TRUE(rtcDecode(r, back));
        TEST_ASSERT_EQUAL_INT64(t, back);
    }
}

void test_decode_rejects_oscillator_stop_flag_and_bad_bcd() {
    uint8_t r[7];
    rtcEncode(1796212800, r);
    time_t out = 7;
    uint8_t os[7]; memcpy(os, r, 7); os[0] |= 0x80;          // oscillator stopped: time is not trustworthy
    TEST_ASSERT_FALSE(rtcDecode(os, out));
    uint8_t bad[7]; memcpy(bad, r, 7); bad[1] = 0x7A;         // not BCD
    TEST_ASSERT_FALSE(rtcDecode(bad, out));
    uint8_t month[7]; memcpy(month, r, 7); month[5] = 0x13;   // month 13
    TEST_ASSERT_FALSE(rtcDecode(month, out));
    TEST_ASSERT_EQUAL_INT64(7, out);                          // untouched on failure
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_encode_known_time_to_bcd_registers);
    RUN_TEST(test_decode_roundtrip_including_leap_day);
    RUN_TEST(test_decode_rejects_oscillator_stop_flag_and_bad_bcd);
    return UNITY_END();
}
