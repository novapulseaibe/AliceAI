#include <unity.h>
#include <cstdint>
#include "core/pcm.h"

void setUp() {}
void tearDown() {}

void test_stereo_to_mono_keeps_left_channel() {
    const int16_t in[] = {1, 9, 2, 8, -3, 7};
    int16_t out[3] = {0, 0, 0};
    TEST_ASSERT_EQUAL_UINT(3, stereoToMono16(in, out, 3));
    TEST_ASSERT_EQUAL_INT16(1, out[0]);
    TEST_ASSERT_EQUAL_INT16(2, out[1]);
    TEST_ASSERT_EQUAL_INT16(-3, out[2]);
}

void test_stereo_to_mono_zero_frames_writes_nothing() {
    int16_t out[1] = {123};
    TEST_ASSERT_EQUAL_UINT(0, stereoToMono16(nullptr, out, 0));
    TEST_ASSERT_EQUAL_INT16(123, out[0]);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_stereo_to_mono_keeps_left_channel);
    RUN_TEST(test_stereo_to_mono_zero_frames_writes_nothing);
    return UNITY_END();
}
