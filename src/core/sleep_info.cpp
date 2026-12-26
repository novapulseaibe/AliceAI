#include "core/sleep_info.h"
#include <algorithm>

SleepInfo sleepInfo(const std::vector<NoteMeta>& notes, const std::vector<AgendaItem>& google,
                    const std::string& today, const std::string& nowHhMm) {
    SleepInfo out;
    auto offer = [&](const std::string& date, const std::string& time, const std::string& text) {
        if (today.empty() || date < today) return;
        if (date == today && !time.empty() && time < nowHhMm) return;
        if (out.hasEvent && (date > out.date || (date == out.date && time >= out.time))) return;
        out.hasEvent = true;
        out.date = date;
        out.time = time;
        out.text = text;
    };
    std::vector<std::pair<std::string, std::string>> open;   // sort key (due date), text
    for (const auto& n : notes) {
        for (const auto& e : n.events) offer(e.date, e.time, e.text);
        for (const auto& t : n.tasks)
            if (!t.done) open.push_back({t.due.empty() ? "9999-99-99" : t.due, t.text});
    }
    for (const auto& g : google) offer(g.date, g.time, g.text);
    std::stable_sort(open.begin(), open.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    out.openTasks = open.size();
    for (size_t i = 0; i < open.size() && i < kSleepTasks; i++) out.tasks.push_back(open[i].second);
    return out;
}
