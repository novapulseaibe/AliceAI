#pragma once
#include <cstdint>

// SDMMC 1-bit, FAT only, mounted at "/sdcard" (use plain fopen/opendir under that prefix).
bool sdMount();             // false if absent, unreadable or not FAT; see sdLastError()
bool sdRemount();           // unmount + mount again: recovers a card pulled out and put back while running
uint64_t sdFreeBytes();     // 0 when not mounted
const char* sdLastError();  // esp_err_to_name of the last mount attempt, e.g. "ESP_ERR_TIMEOUT"
