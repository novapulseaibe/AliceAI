#pragma once
#include <functional>
#include <string>
#include <vector>

// Word wrap for the screen. `fits` says whether a line is narrow enough. A word wider than a whole line
// is cut between characters (never inside a UTF-8 sequence).
std::vector<std::string> wrapText(const std::string& s, const std::function<bool(const std::string&)>& fits);
