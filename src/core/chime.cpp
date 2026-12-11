#include "core/chime.h"
#include <cmath>

int16_t chimeSample(size_t i) {
    if (i >= kChimeSamples) return 0;
    static const float freq[] = {523.25f, 659.25f, 783.99f, 1046.50f};   // C5 E5 G5 C6
    static const float start[] = {0.00f, 0.13f, 0.26f, 0.39f};           // seconds
    const float t = i / 16000.0f, twoPi = 6.2831853f;
    float v = 0;
    for (int n = 0; n < 4; n++) {
        float s = t - start[n];
        if (s < 0) continue;
        float env = (s < 0.02f ? s / 0.02f : 1.0f) * expf(-s / 0.55f);   // soft attack, bell-like decay
        v += env * (sinf(twoPi * freq[n] * s) + 0.18f * sinf(twoPi * 2 * freq[n] * s));
    }
    float left = (kChimeSamples - i) / 16000.0f;
    if (left < 0.25f) v *= left / 0.25f;                                 // no click at the end
    return (int16_t)(v * 7000.0f);                                       // 4 notes x 1.18 peak stays below 32767
}
