#include "hal/fsutil.h"
#include <cerrno>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>

std::string dirOf(const std::string& path) {
    size_t i = path.find_last_of('/');
    return i == std::string::npos ? "" : path.substr(0, i);
}

bool fsMkdirs(const std::string& dirPath) {
    for (size_t i = 1; i <= dirPath.size(); i++) {
        if (i == dirPath.size() || dirPath[i] == '/') {
            std::string part = dirPath.substr(0, i);
            // mkdir() on the mount point itself ("/sdcard") answers EINVAL rather than EEXIST on the FAT
            // VFS, so only create what does not exist yet.
            struct stat st;
            if (stat(part.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) continue;
            if (mkdir(part.c_str(), 0775) != 0 && errno != EEXIST) return false;
        }
    }
    return true;
}

bool fsWriteAtomic(const std::string& path, const std::string& data) {
    std::string tmp = path + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
    ok = (fflush(f) == 0) && ok;
    ok = (fsync(fileno(f)) == 0) && ok;
    ok = (fclose(f) == 0) && ok;   // never delete the good file unless the new one was fully written
    if (!ok) { unlink(tmp.c_str()); return false; }
    unlink(path.c_str());  // FAT cannot rename over an existing file; notesScan() recovers a lone .tmp
    return rename(tmp.c_str(), path.c_str()) == 0;
}

bool fsReadAll(const std::string& path, std::string& out, size_t maxBytes) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    out.clear();
    char buf[512];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        out.append(buf, n);
        if (out.size() > maxBytes) { fclose(f); return false; }
    }
    fclose(f);
    return true;
}
