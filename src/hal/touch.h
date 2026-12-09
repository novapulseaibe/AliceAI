#pragma once
#include <cstdint>

struct TouchPoint { bool down; int16_t x, y; };

bool touchInit();          // resets the FT6336 and probes it on the shared I2C bus
TouchPoint touchRead();    // non-blocking; down=false when no finger
