#pragma once
#include <string>

// Google-only events of the synced month, in /sdcard/agenda.json (built by core/agenda.h, read by the web viewer).
// Replaced as a whole at each sync, so it never holds more than one month.
std::string agendaLoad();                        // the file, or {"items":[]} when missing or unreadable
bool agendaSave(const std::string& json);        // atomic write
