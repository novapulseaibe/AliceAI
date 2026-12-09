#pragma once
#include <cstddef>
#include <string>
#include <vector>

// The user's tag list (edited in the web viewer, chosen on the device after each recording). Pure logic, no hardware.

constexpr size_t kMaxTagList = 10;   // tags in the list: the picker must stay short enough to scroll with one button
constexpr size_t kMaxTagLen = 20;    // characters, not bytes

// Trim, drop control characters, clamp each tag to kMaxTagLen characters (never inside a UTF-8 sequence), drop
// empties, drop duplicates (only ASCII case is folded, the first spelling wins), keep at most kMaxTagList.
std::vector<std::string> sanitizeTagList(const std::vector<std::string>& in);

// {"tags":["a","b"]}, at most 4 KB. Non-string entries are ignored, the rest is sanitized. False on anything else.
bool tagListFromJson(const std::string& json, std::vector<std::string>& out);
std::string tagListToJson(const std::vector<std::string>& tags);

// `first` (the user's choice) then the tags of `more` that are not already there, at most `max` in total.
std::vector<std::string> mergeTags(const std::vector<std::string>& first, const std::vector<std::string>& more, size_t max);

// Cursor + check marks of the picker shown after a recording: one row per tag, then a final "Valider" row.
class TagPicker {
public:
    explicit TagPicker(std::vector<std::string> tags);
    size_t rows() const { return tags_.size() + 1; }
    size_t cursor() const { return cursor_; }
    bool onValidateRow() const { return cursor_ == tags_.size(); }
    void next();                              // the lower side button: down one row, wraps to the top
    void prev();                              // the upper side button: up one row, wraps to Valider
    bool press();                             // a tap: toggles the tag under the cursor; true when it was the Valider row
    bool checked(size_t row) const { return row < tags_.size() && checked_[row]; }
    const std::string& label(size_t row) const { return tags_[row]; }   // row < rows() - 1
    std::vector<std::string> selected() const;   // checked tags, in list order
private:
    std::vector<std::string> tags_;
    std::vector<bool> checked_;
    size_t cursor_ = 0;
};
