#include "size_text.hpp"

#include <array>
#include <cstdio>

namespace opensu::ui {
namespace {

constexpr double unit = 1000.0;
constexpr int secondsPerMinute = 60;
constexpr int secondsPerHour = 3600;

} // namespace

std::string sizeText(std::uint64_t bytes) {
    constexpr std::array units{"B", "KB", "MB", "GB", "TB"};
    auto size = static_cast<double>(bytes);
    std::size_t at = 0;
    while (size >= unit && at + 1 < units.size()) {
        size /= unit;
        ++at;
    }
    std::array<char, 32> text{};
    std::snprintf(text.data(), text.size(), at == 0 ? "%.0f %s" : "%.1f %s", size, units[at]);
    return text.data();
}

std::string shortCount(std::uint64_t count) {
    const auto scaled = [count](std::uint64_t unit, const char* suffix) {
        const std::uint64_t tenths = count * 10 / unit;
        std::string text = std::to_string(tenths / 10);
        if (tenths < 100 && tenths % 10 != 0) {
            text += "." + std::to_string(tenths % 10);
        }
        return text + suffix;
    };
    if (count >= 1000000) {
        return scaled(1000000, "M");
    }
    return count >= 1000 ? scaled(1000, "K") : std::to_string(count);
}

std::string timeLeftText(int seconds) {
    if (seconds >= secondsPerHour) {
        const int minutes = (seconds % secondsPerHour) / secondsPerMinute;
        return std::to_string(seconds / secondsPerHour) + " h " + std::to_string(minutes) +
               " min left";
    }
    if (seconds >= secondsPerMinute) {
        return std::to_string((seconds + secondsPerMinute - 1) / secondsPerMinute) + " min left";
    }
    return std::to_string(seconds) + " s left";
}

std::string transferText(const library::Transfer& transfer) {
    std::string text;
    if (transfer.total > 0) {
        text = sizeText(transfer.done) + " of " + sizeText(transfer.total);
    }
    if (transfer.secondsLeft) {
        text += (text.empty() ? "" : "  ·  ") + timeLeftText(*transfer.secondsLeft);
    }
    return text;
}

} // namespace opensu::ui
