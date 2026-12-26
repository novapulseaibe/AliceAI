#pragma once
#include <ctime>
#include <string>
#include <vector>
#include "core/meta.h"

// Two-way Google Calendar sync, device side. Pure logic: the network call lives in net/sync_client.cpp.
// Only title, date and time travel. Always one rolling month (today .. today + kAgendaDays) so memory stays small.
// The server (server/transcribe_service.py, POST /agenda/sync) holds the Google credentials; Google wins on conflicts.

constexpr int kAgendaDays = 30;
constexpr size_t kAgendaMaxEvents = 200;    // sent per sync (the server refuses more)
constexpr size_t kAgendaMaxInbound = 100;   // Google events kept on the SD card

struct AgendaWindow { std::string from, to; };   // "YYYY-MM-DD", both included, local days

// An event that exists in Google only (not an AliceAI appointment). `time` empty = all day.
struct AgendaItem { std::string gid, text, date, time; };

AgendaWindow agendaWindow(time_t now, const char* tz);

// Request body: the appointments of the window (Done notes), each with its key "<noteId>.<index>" and its gid.
std::string buildAgendaRequest(const std::vector<NoteMeta>& notes, const AgendaWindow& w);

struct AgendaResult {
    std::vector<AgendaItem> inbound;
    std::vector<std::string> changedNotes;   // ids of the notes whose meta must be rewritten
};

// Applies {"links","updates","gone","inbound"} to `notes`: links set the gid, updates overwrite title/date/time,
// gone removes the appointment. Unknown keys and malformed entries are skipped. False when `json` is not a reply.
bool applyAgendaResponse(std::vector<NoteMeta>& notes, const std::string& json, AgendaResult& out);

// What the viewer reads from /sdcard/agenda.json, and the Google events read back from it.
std::string agendaStoreToJson(const AgendaWindow& w, time_t syncedAt, const std::vector<AgendaItem>& items);
std::vector<AgendaItem> agendaItemsFromStore(const std::string& json);
