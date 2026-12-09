#pragma once
#include <string>
#include <vector>
#include "core/meta.h"

// "/sdcard" + notePath(id, ext): the real path of a note file.
std::string noteFile(const std::string& id, const char* ext);

bool noteWriteMeta(const NoteMeta& m);   // creates folders, atomic write of <id>.json
std::vector<NoteMeta> notesScan();       // every valid <id>.json under /sdcard/notes (unsorted)
