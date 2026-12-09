#pragma once
#include <ctime>
#include <string>
#include "core/http_util.h"

// Serverless mode: the device calls OpenAI itself. Same behaviour as server/transcribe_service.py.

// "sk-" then letters, digits, '-' or '_' only (it goes into an HTTP header and the setup page).
bool isValidApiKey(const std::string& key);

// "sk-...a1b2": enough to recognise the saved key, never enough to use it.
std::string maskApiKey(const std::string& key);

// The note's local date and the next 14 days with their weekday: models are unreliable at weekday arithmetic.
std::string calendarHint(time_t recordedAt);

// POST /v1/audio/transcriptions. Stream: head, WAV bytes, tail.
Multipart buildTranscriptionMultipart(const std::string& boundary);

// False when the reply has no "text" string.
bool parseTranscription(const std::string& body, std::string& textOut);

// JSON body for POST /v1/chat/completions.
std::string buildStructureRequest(const std::string& transcript, const std::string& hint);

// The JSON a server would have answered, ready for applyServerResponse(). `chatBody` is empty when the
// summary call failed: the note then keeps the start of the transcript as its title.
std::string openAiNoteJson(const std::string& id, const std::string& transcript, const std::string& chatBody);
