#pragma once
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

enum class Status { Pending, Done };

// An action extracted from the recording. `due` is "YYYY-MM-DD" or empty.
struct Task {
    std::string text, due;
    bool done = false;
};

// An appointment extracted from the recording. `date` is "YYYY-MM-DD" (always set), `time` is "HH:MM" or empty (all day).
// `gid` is the Google Calendar event id once the agenda sync has linked it (empty before).
struct Appointment {
    std::string text, date, time, gid;
};

struct NoteMeta {
    std::string id;
    time_t recordedAt = 0;
    uint32_t durationMs = 0;
    Status status = Status::Pending;
    uint8_t attempts = 0;
    std::string title, summary;
    std::vector<std::string> tags;
    std::vector<Task> tasks;
    std::vector<Appointment> events;   // not "Event": that name is the UI input enum in core/ui_state.h
};

// Shape checks and cut for text that comes from outside (server, Google): "YYYY-MM-DD", "HH:MM", and a UTF-8-safe clamp.
bool isIsoDate(const std::string& s);
bool isHhMm(const std::string& s);
std::string clampUtf8(std::string s, size_t max);

// Ticks / unticks one task. False when `index` is out of range.
bool setTaskDone(NoteMeta& m, size_t index, bool done);

// A correction made in the viewer: {"title","tags":[],"tasks":[{"text","due","done"}]}. Same limits as a server
// reply. False (nothing changed) for a pending note, bad JSON, a missing field or an empty title.
bool applyNoteEdit(NoteMeta& m, const std::string& json);

// The note's .md after an edit: title, tasks and tags are rewritten around the transcription. When the old text
// no longer matches `before` (agenda sync moved an appointment), only the title line changes.
std::string editedMarkdown(const std::string& md, const NoteMeta& before, const NoteMeta& after);

std::string metaToJson(const NoteMeta& m);

// Rejects: not JSON, input > 8 KB, missing/forged id (see isValidNoteId), unknown status.
bool metaFromJson(const std::string& json, NoteMeta& out);

// Server response: {"id","titre","resume","tags","taches"?,"rdv"?,"texte"}. On any problem returns false and
// leaves `m` and `markdownOut` untouched. `texte` may be empty (silent recording), `titre` may not.
bool applyServerResponse(NoteMeta& m, const std::string& json, std::string& markdownOut);

// JSON array of notes, newest first; no full text.
std::string buildIndexJson(std::vector<NoteMeta> notes);
