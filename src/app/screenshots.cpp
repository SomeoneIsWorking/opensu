#include "screenshots.hpp"

#include <SDL3/SDL_filesystem.h>

#include <array>
#include <ctime>
#include <system_error>
#include <utility>

#include "clock/local_time.hpp"

namespace opensu::app {
namespace {

/// `openSU 2026-12-23 10-04-31`: the local time, in a name every file system takes.
std::string nameAt(std::chrono::system_clock::time_point at) {
    const std::tm local = clock::localTime(std::chrono::system_clock::to_time_t(at));
    std::array<char, 64> text{};
    const std::size_t length = std::strftime(text.data(), text.size(), "%Y-%m-%d %H-%M-%S", &local);
    return std::string{text.data(), length};
}

/// The first name for `stem` no file in `folder` has.
std::filesystem::path freeName(const std::filesystem::path& folder, const std::string& stem) {
    std::filesystem::path file = folder / (stem + ".png");
    std::error_code error;
    for (int copy = 2; std::filesystem::exists(file, error); ++copy) {
        file = folder / (stem + " (" + std::to_string(copy) + ").png");
    }
    return file;
}

} // namespace

std::filesystem::path screenshotFolder() {
    const char* pictures = SDL_GetUserFolder(SDL_FOLDER_PICTURES);
    return pictures == nullptr ? std::filesystem::path{}
                               : std::filesystem::path{pictures} / "openSU";
}

Screenshots::Screenshots(host::Spawner spawn, bool insideGamescope, std::filesystem::path folder,
                         Say say)
    : spawn_{std::move(spawn)}, insideGamescope_{insideGamescope}, folder_{std::move(folder)},
      say_{std::move(say)} {
}

void Screenshots::take(Clock::time_point now, std::chrono::system_clock::time_point at) {
    if (pending_) {
        return;
    }
    if (!insideGamescope_ || !spawn_) {
        say_("Screenshots work in openSU's own session. Here, use the desktop's.", false);
        return;
    }
    std::error_code error;
    if (!folder_.empty()) {
        std::filesystem::create_directories(folder_, error);
    }
    if (folder_.empty() || error) {
        say_("Couldn't take a screenshot: there is no Pictures folder to save it in.", true);
        return;
    }
    const std::filesystem::path file = freeName(folder_, nameAt(at));
    // Not `gamescope_control.take_screenshot`: Gamescope tells Steam of those, and Steam moves the
    // file.
    std::unique_ptr<host::Holder> asker = spawn_("gamescopectl", {"screenshot", file.string()});
    if (!asker) {
        say_("Couldn't take a screenshot: gamescopectl is not installed.", true);
        return;
    }
    pending_ = Pending{.file = file, .asked = now, .asker = std::move(asker)};
}

void Screenshots::service(Clock::time_point now) {
    if (!pending_) {
        return;
    }
    std::error_code error;
    if (std::filesystem::exists(pending_->file, error)) {
        say_("Screenshot saved in " + folder_.parent_path().filename().string() + " › " +
                 folder_.filename().string() + ".",
             false);
        pending_.reset();
    } else if (now - pending_->asked >= writeWait) {
        say_("Couldn't take a screenshot: Gamescope wrote none.", true);
        pending_.reset();
    }
}

} // namespace opensu::app
