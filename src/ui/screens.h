#pragma once
#include "core/sleep_info.h"
#include <cstdint>
#include <string>
#include <vector>
#include "core/meta.h"
#include "core/tags.h"
#include "core/ui_state.h"

struct HomeData {
    std::string date;   // "02 DÉC", or "-- ---" while the clock is not set
    int battery;        // 0..100
    uint16_t ideas, pending;
};

void screensInit();
void drawTagPicker(const TagPicker& p);                            // after a recording: tags to check, then Valider
void drawIntro();                                                  // "AliceAI" being handwritten, left to right
void drawSplash(bool full = false);                                // boot / sleep picture, full-screen 200x200 (full = clean full refresh)
void drawHome(const HomeData& d);
void drawMenu(size_t pending);
void drawSleepInfo(const SleepInfo& info, const std::string& date, const std::string& today);
void drawRecording();                                              // drawn once; the panel stays still while recording
void drawIdeas(const std::vector<NoteMeta>& newestFirst, size_t selected);   // the 4 notes around `selected`
// One note: title, summary (`summaryPage` wraps around when it is long), and the listen button.
void drawIdea(const NoteMeta& n, size_t index, size_t total, size_t summaryPage, bool playing);
constexpr size_t kIdeasPerPage = 4;
void drawNotice(const char* title, const char* line1, const char* line2);   // placeholder + error screens

// Which Event a tap at (x,y) means on screen `s` (Event::None when it hits nothing).
Event hitTest(Screen s, int16_t x, int16_t y);
