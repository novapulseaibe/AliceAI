#include "core/wrap.h"

static size_t charLen(const std::string& s, size_t i) {
    size_t n = 1;
    while (i + n < s.size() && ((unsigned char)s[i + n] & 0xC0) == 0x80) n++;
    return n;
}

std::vector<std::string> wrapText(const std::string& s, const std::function<bool(const std::string&)>& fits) {
    std::vector<std::string> lines;
    std::string line;
    size_t pos = 0;
    while ((pos = s.find_first_not_of(" \r\n\t", pos)) != std::string::npos) {
        size_t end = s.find_first_of(" \r\n\t", pos);
        if (end == std::string::npos) end = s.size();
        std::string word = s.substr(pos, end - pos);
        pos = end;
        std::string joined = line.empty() ? word : line + " " + word;
        if (fits(joined)) { line = joined; continue; }
        if (!line.empty()) lines.push_back(line);
        line.clear();
        for (size_t i = 0; i < word.size();) {
            std::string c = word.substr(i, charLen(word, i));
            if (!line.empty() && !fits(line + c)) { lines.push_back(line); line.clear(); }
            line += c;
            i += c.size();
        }
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}
