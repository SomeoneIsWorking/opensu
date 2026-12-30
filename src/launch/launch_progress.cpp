#include "launch_progress.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>

namespace opensu::launch {
namespace {

std::string percent(double fraction) {
    return std::to_string(static_cast<int>(fraction * 100.0)) + "%";
}

/// The last line of `log` with words in it, cut to what a card shows.
std::string lastWords(const std::filesystem::path& log) {
    constexpr std::streamoff tail = 4096;
    constexpr std::size_t shown = 120;
    std::ifstream file{log, std::ios::binary | std::ios::ate};
    if (!file) {
        return {};
    }
    file.seekg(std::max<std::streamoff>(0, file.tellg() - tail));
    const std::string text{std::istreambuf_iterator<char>{file}, {}};
    const std::size_t last = text.find_last_not_of(" \t\r\n");
    if (last == std::string::npos) {
        return {};
    }
    const std::size_t start = text.find_last_of("\r\n", last) + 1;
    std::size_t length = std::min(last + 1 - start, shown);
    // Never half a UTF-8 character.
    while (length > 0 && start + length < text.size() &&
           (static_cast<unsigned char>(text[start + length]) & 0xC0U) == 0x80U) {
        --length;
    }
    return text.substr(start, length);
}

} // namespace

LaunchProgress awaitedPicture(std::chrono::milliseconds waited, const std::filesystem::path& log,
                              LaunchProgress::Stage before) {
    if (waited < quietAfter) {
        return {.stage = before};
    }
    return {.stage = LaunchProgress::Stage::Quiet, .task = lastWords(log)};
}

std::string describe(const LaunchProgress& progress) {
    switch (progress.stage) {
    case LaunchProgress::Stage::WaitingForSteam:
        return "Waiting for Steam to sign in";
    case LaunchProgress::Stage::Updating:
        return "Updating · " + percent(progress.fraction);
    case LaunchProgress::Stage::Installing:
        return "Installing · " + percent(progress.fraction);
    case LaunchProgress::Stage::Starting:
        return "Starting…";
    case LaunchProgress::Stage::Preparing:
        return progress.task.empty() ? "Starting…" : progress.task;
    case LaunchProgress::Stage::Loading:
        return "Loading";
    case LaunchProgress::Stage::BetweenWindows:
        return "Waiting for the game";
    case LaunchProgress::Stage::Closing:
        return "Closing…";
    case LaunchProgress::Stage::Quiet:
        return "No picture from the game yet" +
               (progress.task.empty() ? std::string{} : " · " + progress.task);
    case LaunchProgress::Stage::Cancelling:
        return "Cancelling";
    }
    return "Starting…";
}

} // namespace opensu::launch
