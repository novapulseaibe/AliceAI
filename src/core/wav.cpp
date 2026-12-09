#include "core/wav.h"
#include <cstring>

static const uint32_t kRate = 16000;
static const uint16_t kChannels = 1, kBits = 16;

static void put32(uint8_t* p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void put16(uint8_t* p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
static uint32_t get32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

void wavHeader(uint8_t out[44], uint32_t dataBytes) {
    memcpy(out, "RIFF", 4);
    put32(out + 4, 36 + dataBytes);
    memcpy(out + 8, "WAVEfmt ", 8);
    put32(out + 16, 16);
    put16(out + 20, 1);  // PCM
    put16(out + 22, kChannels);
    put32(out + 24, kRate);
    put32(out + 28, kRate * kChannels * kBits / 8);
    put16(out + 32, kChannels * kBits / 8);
    put16(out + 34, kBits);
    memcpy(out + 36, "data", 4);
    put32(out + 40, dataBytes);
}

uint32_t wavDataBytesFromFileSize(uint32_t fileSize) {
    if (fileSize <= 44) return 0;
    return (fileSize - 44) & ~1u;
}

bool wavNeedsRepair(const uint8_t hdr[44], uint32_t fileSize) {
    uint32_t real = wavDataBytesFromFileSize(fileSize);
    return real > 0 && get32(hdr + 40) != real;
}
