#include <unity.h>
#include <cstdlib>
#include "core/chime.h"

void setUp() {}
void tearDown() {}

static int peak(size_t from, size_t to) {
    int p = 0;
    for (size_t i = from; i < to; i++) if (std::abs(chimeSample(i)) > p) p = std::abs(chimeSample(i));
    return p;
}

void test_chime_starts_silent_is_audible_and_fades_out_without_clipping() {
    TEST_ASSERT_EQUAL_INT16(0, chimeSample(0));
    TEST_ASSERT_TRUE(peak(0, kChimeSamples) > 8000);
    TEST_ASSERT_TRUE(peak(0, kChimeSamples) < 32000);
    TEST_ASSERT_TRUE(peak(kChimeSamples - 160, kChimeSamples) < 200);
    TEST_ASSERT_EQUAL_INT16(0, chimeSample(kChimeSamples));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_chime_starts_silent_is_audible_and_fades_out_without_clipping);
    return UNITY_END();
}
