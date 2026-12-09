#pragma once
#include <cstdint>

// 44-byte header for 16 kHz, mono, 16-bit PCM.
void wavHeader(uint8_t out[44], uint32_t dataBytes);

// True when the header says "no audio" (data size 0) or disagrees with the real file size
// while the file holds audio: the recording was interrupted before the header was finalized.
bool wavNeedsRepair(const uint8_t hdr[44], uint32_t fileSize);

// Audio bytes actually present (whole 16-bit samples only).
uint32_t wavDataBytesFromFileSize(uint32_t fileSize);
