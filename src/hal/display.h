#pragma once
#include <GxEPD2_BW.h>
#include "hal/pins.h"

// 1.54" 200x200 SSD1681 panel (GxEPD2_154_D67), full-buffer mode in PSRAM-free RAM (5 KB).
using EpdPanel = GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT>;
extern EpdPanel epd;

bool displayInit();                       // powers the panel, inits SPI and GxEPD2
void displayShowText(const char* line);   // one line, full refresh; debugging / bring-up only
