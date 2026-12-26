#pragma once
#include <string>
#include <vector>
#include "core/agenda.h"
#include "core/meta.h"

// What the panel shows while the board sleeps: the next appointment and the most urgent open tasks.
struct SleepInfo {
    bool hasEvent = false;
    std::string date, time, text;     // "YYYY-MM-DD", "HH:MM" or empty (all day)
    std::vector<std::string> tasks;   // the first kSleepTasks open tasks, soonest due date first, undated last
    size_t openTasks = 0;
    bool empty() const { return !hasEvent && !openTasks; }
};

constexpr size_t kSleepTasks = 3;

// `today` "YYYY-MM-DD" and `nowHhMm` "HH:MM" are local. An empty `today` (clock unset) gives no appointment.
SleepInfo sleepInfo(const std::vector<NoteMeta>& notes, const std::vector<AgendaItem>& google,
                    const std::string& today, const std::string& nowHhMm);
