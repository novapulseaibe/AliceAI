#pragma once
#include <string>
#include <vector>

// The tag list lives in /sdcard/tags.json (edited from the web viewer). Not a secret, so not in NVS.
std::vector<std::string> tagsLoad();                    // empty when the file is missing or invalid
bool tagsSave(const std::vector<std::string>& tags);    // sanitized and written atomically
