#include <unity.h>
#include <cstdint>
#include "core/wav.h"

void setUp() {}
void tearDown() {}

static uint32_t le32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t le16(const uint8_t* p) { return p[0] | (p[1] << 8); }

void test_header_describes_16khz_mono_16bit_pcm() {
    uint8_t h[44];
    wavHeader(h, 32000);
    TEST_ASSERT_EQUAL_MEMORY("RIFF", h, 4);
    TEST_ASSERT_EQUAL_UINT32(32036, le32(h + 4));
    TEST_ASSERT_EQUAL_MEMORY("WAVE", h + 8, 4);
    TEST_ASSERT_EQUAL_MEMORY("fmt ", h + 12, 4);
    TEST_ASSERT_EQUAL_UINT16(1, le16(h + 20));    // PCM
    TEST_ASSERT_EQUAL_UINT16(1, le16(h + 22));    // mono
    TEST_ASSERT_EQUAL_UINT32(16000, le32(h + 24));
    TEST_ASSERT_EQUAL_UINT32(32000, le32(h + 28));  // byte rate
    TEST_ASSERT_EQUAL_UINT16(16, le16(h + 34));
    TEST_ASSERT_EQUAL_MEMORY("data", h + 36, 4);
    TEST_ASSERT_EQUAL_UINT32(32000, le32(h + 40));
}

void test_header_with_zero_data_needs_repair_only_when_file_has_audio() {
    uint8_t h[44];
    wavHeader(h, 0);
    TEST_ASSERT_TRUE(wavNeedsRepair(h, 32044));
    TEST_ASSERT_FALSE(wavNeedsRepair(h, 44));
    TEST_ASSERT_FALSE(wavNeedsRepair(h, 0));
}

void test_consistent_header_does_not_need_repair() {
    uint8_t h[44];
    wavHeader(h, 32000);
    TEST_ASSERT_FALSE(wavNeedsRepair(h, 32044));
}

void test_data_bytes_from_file_size() {
    TEST_ASSERT_EQUAL_UINT32(0, wavDataBytesFromFileSize(0));
    TEST_ASSERT_EQUAL_UINT32(0, wavDataBytesFromFileSize(44));
    TEST_ASSERT_EQUAL_UINT32(32000, wavDataBytesFromFileSize(32044));
    TEST_ASSERT_EQUAL_UINT32(0, wavDataBytesFromFileSize(45));      // odd trailing byte dropped
    TEST_ASSERT_EQUAL_UINT32(2, wavDataBytesFromFileSize(47));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_header_describes_16khz_mono_16bit_pcm);
    RUN_TEST(test_header_with_zero_data_needs_repair_only_when_file_has_audio);
    RUN_TEST(test_consistent_header_does_not_need_repair);
    RUN_TEST(test_data_bytes_from_file_size);
    return UNITY_END();
}
