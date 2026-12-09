#include "hal/notes_store.h"
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include "core/ids.h"
#include "hal/fsutil.h"

std::string noteFile(const std::string& id, const char* ext) { return "/sdcard" + notePath(id, ext); }

bool noteWriteMeta(const NoteMeta& m) {
    if (!isValidNoteId(m.id)) return false;
    std::string path = noteFile(m.id, "json");
    return fsMkdirs(dirOf(path)) && fsWriteAtomic(path, metaToJson(m));
}

static bool endsWith(const std::string& s, const char* suf) {
    size_t n = strlen(suf);
    return s.size() >= n && s.compare(s.size() - n, n, suf) == 0;
}

static void scanDir(const std::string& dir, int depth, std::vector<NoteMeta>& out) {
    DIR* d = opendir(dir.c_str());
    if (!d) return;
    struct dirent* e;
    while ((e = readdir(d)) != nullptr) {
        std::string name = e->d_name;
        if (name == "." || name == "..") continue;
        std::string path = dir + "/" + name;
        if (e->d_type == DT_DIR) {
            if (depth < 3) scanDir(path, depth + 1, out);
            continue;
        }
        // an interrupted atomic write leaves "<id>.json.tmp" and no "<id>.json": promote it
        if (endsWith(name, ".json.tmp")) {
            std::string final = path.substr(0, path.size() - 4);
            struct stat st;
            if (stat(final.c_str(), &st) != 0) rename(path.c_str(), final.c_str());
            continue;
        }
        if (!endsWith(name, ".json")) continue;
        std::string text;
        NoteMeta m;
        if (fsReadAll(path, text, 8 * 1024) && metaFromJson(text, m)) out.push_back(m);
    }
    closedir(d);
}

std::vector<NoteMeta> notesScan() {
    std::vector<NoteMeta> out;
    scanDir("/sdcard/notes", 0, out);
    return out;
}
