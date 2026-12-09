#pragma once
#include <cstdint>
#include <ctime>
#include <string>

// "YYYYMMDDTHHMMSS-xxxx" (UTC), or "u<8 hex>" when the clock is not set.
std::string makeNoteId(time_t now, uint32_t rnd);

// "/notes/YYYY/MM/<id>.<ext>" or "/notes/unsorted/<id>.<ext>".
std::string notePath(const std::string& id, const char* ext);

// Safe to use in a path: only [0-9a-f], 'T', '-', 'u'; 1..40 chars.
bool isValidNoteId(const std::string& id);
