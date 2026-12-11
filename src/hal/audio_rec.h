#pragma once
#include <ctime>
#include <string>
#include "core/meta.h"
#include "core/ui_state.h"

// Records 16 kHz mono 16-bit WAV straight to the SD card. A capture task fills a 128 KB PSRAM ring
// buffer; recPump() drains it to the file, so an SD write stall never drops microphone samples.

bool recStart(time_t now, std::string& idOut);  // false (nothing left behind) if SD/codec unusable
Event recPump();                                 // call often while recording; Event::None normally
bool recStop(NoteMeta& out);                     // finalizes WAV header + <id>.json (status Pending)
bool recActive();
// Plays a note's WAV on the speaker. Blocks until the end or until `stop` returns true.
bool recPlay(const std::string& id, bool (*stop)());
bool recChime();   // the 2 s start-up sound (blocks while it plays)
const char* recLastError();                      // short reason of the last failed recStart(), for the screen
int recRepairOrphans();                          // fix WAVs left unfinished by a power cut; returns count
