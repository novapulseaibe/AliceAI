#pragma once
#include "core/meta.h"
#include "core/sync_policy.h"

// Polled during transfers; returning true abandons the send (note stays Pending, attempts untouched).
void syncSetAbortCheck(bool (*fn)());

// Streams <id>.wav to the webhook (multipart, bearer token from NVS). On 200 writes <id>.md then <id>.json (Done);
// on any other outcome bumps `attempts`, keeps the note Pending and leaves the audio untouched. Needs Wi-Fi.
SyncKind syncOne(NoteMeta& m);

// Pending notes, oldest first. Stops on auth/network failure or user abort; a single bad note is skipped (syncStopsQueue). Returns how many became Done.
// `firstFailure` (optional) receives the first non-Ok outcome, so the caller can tell the user why nothing was sent.
int syncAllPending(SyncKind* firstFailure = nullptr);

// HTTP status of the last request made by syncOne() (0 when none was received).
int syncLastHttpStatus();

// Two-way Google Calendar sync of one rolling month (see core/agenda.h): POSTs the appointments to <server of the Settings>/agenda/sync,
// links / updates / removes the appointments of the notes (meta rewritten) and stores the Google-only events in /sdcard/agenda.json.
// Needs Wi-Fi, the server URL + token (not available in OpenAI-only mode) and a valid clock. LocalError = not possible from here.
SyncKind agendaSyncNow();
