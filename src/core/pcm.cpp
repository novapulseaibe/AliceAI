#include "core/pcm.h"

size_t stereoToMono16(const int16_t* stereo, int16_t* mono, size_t frames) {
    for (size_t i = 0; i < frames; i++) mono[i] = stereo[2 * i];
    return frames;
}
