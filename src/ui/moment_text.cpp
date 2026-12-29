#include "moment_text.hpp"

#include <ctime>

#include "clock/local_time.hpp"
#include "clock_text.hpp"

namespace opensu::ui {

std::string momentText(std::chrono::system_clock::time_point at) {
    const std::tm parts = clock::localTime(std::chrono::system_clock::to_time_t(at));
    std::string text(32, '\0');
    text.resize(std::strftime(text.data(), text.size(), "%Y-%m-%d %H:%M", &parts));
    return text;
}

std::string dayText(std::chrono::system_clock::time_point at,
                    std::chrono::system_clock::time_point now) {
    using std::chrono::system_clock;
    const std::tm day = clock::localTime(system_clock::to_time_t(at));
    const std::tm today = clock::localTime(system_clock::to_time_t(now));
    const auto same = [&day](const std::tm& other) {
        return day.tm_year == other.tm_year && day.tm_yday == other.tm_yday;
    };
    if (same(today)) {
        return "Today";
    }
    std::tm noonBefore = today;
    noonBefore.tm_mday -= 1;
    noonBefore.tm_hour = 12;
    noonBefore.tm_isdst = -1;
    if (std::mktime(&noonBefore) != -1 && same(noonBefore)) {
        return "Yesterday";
    }
    constexpr int firstYear = 1900;
    const std::string text = ClockText::date(day.tm_wday, day.tm_mday, day.tm_mon);
    return day.tm_year == today.tm_year ? text
                                        : text + " " + std::to_string(day.tm_year + firstYear);
}

std::string hourText(std::chrono::system_clock::time_point at) {
    const std::tm parts = clock::localTime(std::chrono::system_clock::to_time_t(at));
    return ClockText::format(parts.tm_hour, parts.tm_min, clock::localeClock24Hour());
}

} // namespace opensu::ui
