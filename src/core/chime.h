#pragma once
#include <cstddef>
#include <cstdint>

// Start-up chime: a rising C major arpeggio whose notes ring together and fade out. 2 s at 16 kHz mono.
constexpr size_t kChimeSamples = 32000;
int16_t chimeSample(size_t i);   // 0 past the end
