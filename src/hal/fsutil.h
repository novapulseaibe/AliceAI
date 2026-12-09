#pragma once
#include <string>

// Plain POSIX paths under "/sdcard" (see sdcard.h).
bool fsMkdirs(const std::string& dirPath);                              // mkdir -p
bool fsWriteAtomic(const std::string& path, const std::string& data);   // write path.tmp, then replace path
bool fsReadAll(const std::string& path, std::string& out, size_t maxBytes);
std::string dirOf(const std::string& path);
