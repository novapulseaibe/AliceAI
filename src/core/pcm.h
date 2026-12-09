#pragma once
#include <cstddef>
#include <cstdint>

// The ES8311 delivers interleaved stereo; we store mono. Keeps the left channel.
// Returns the number of frames written to `mono`.
size_t stereoToMono16(const int16_t* stereo, int16_t* mono, size_t frames);
