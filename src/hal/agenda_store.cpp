#include "hal/agenda_store.h"
#include "hal/fsutil.h"

static const char* kPath = "/sdcard/agenda.json";

std::string agendaLoad() {
    std::string text;
    if (!fsReadAll(kPath, text, 48 * 1024) || text.empty()) return "{\"items\":[]}";
    return text;
}

bool agendaSave(const std::string& json) { return fsWriteAtomic(kPath, json); }
