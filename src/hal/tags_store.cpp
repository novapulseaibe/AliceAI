#include "hal/tags_store.h"
#include "core/tags.h"
#include "hal/fsutil.h"

static const char* kPath = "/sdcard/tags.json";

std::vector<std::string> tagsLoad() {
    std::string text;
    std::vector<std::string> tags;
    if (!fsReadAll(kPath, text, 4096) || !tagListFromJson(text, tags)) tags.clear();
    return tags;
}

bool tagsSave(const std::vector<std::string>& tags) {
    return fsWriteAtomic(kPath, tagListToJson(sanitizeTagList(tags)));
}
