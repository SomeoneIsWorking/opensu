// Command opensu-pads is openSU's pad service: it holds every controller for the whole OS and gives
// every program a calibrated virtual pad of each (`gamepad::EvdevPads` as `PadReader::Service`),
// with the player's calibrations from openSU's settings, read again whenever the file is replaced.
// A systemd user unit runs it (packaging/systemd/opensu-pads.service).
#include <array>
#include <csignal>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

#include <poll.h>
#include <sys/inotify.h>
#include <sys/signalfd.h>
#include <unistd.h>

#include "config/config.hpp"
#include "gamepad/evdev_pads.hpp"
#include "gamepad/pad_service_lock.hpp"
#include "lucent/log.h"
#include "settings/keyboard_setting.hpp"
#include "settings/pad_calibration_setting.hpp"

namespace {

constexpr std::string_view usage =
    "usage: opensu-pads [--inputs DIR]\n"
    "\n" OPENSU_DISPLAY_NAME "'s pad service: it holds every controller for the whole system and\n"
    "gives every program a virtual pad of each, calibrated as " OPENSU_DISPLAY_NAME "'s settings\n"
    "say and read again when they change, with Guide and the back buttons; a handheld's own\n"
    "buttons beside the screen (the ROG Ally's) are Guide and the quick menu on its pad.\n"
    "While it runs, " OPENSU_DISPLAY_NAME " reads its pads in place of the controllers.\n"
    "\n"
    "  --inputs DIR  read the pads linked into DIR rather than /dev/input\n"
    "\n"
    "Exit status: 0 on SIGTERM or SIGINT, 1 when it cannot run (another opensu-pads runs, the\n"
    "input directory cannot be watched).\n";

std::system_error lastError(const char* what) {
    return std::system_error{errno, std::generic_category(), what};
}

/// The settings file's calibrations, applied when they differ from `applied`.
void applyCalibrations(opensu::gamepad::EvdevPads& pads, const std::filesystem::path& file,
                       opensu::gamepad::PadCalibrations& applied) {
    opensu::gamepad::PadCalibrations calibrations = opensu::settings::readPadCalibrations(file);
    if (calibrations == applied) {
        return;
    }
    lucent::info("pads", "{} pads calibrated from {}", calibrations.size(), file.string());
    applied = calibrations;
    pads.setCalibrations(std::move(calibrations));
}

/// Serves the pads in `inputs` until SIGTERM or SIGINT.
void serve(const std::filesystem::path& inputs) {
    const opensu::config::Config config = opensu::config::read();
    sigset_t stops{};
    sigemptyset(&stops);
    sigaddset(&stops, SIGTERM);
    sigaddset(&stops, SIGINT);
    // Blocked before any thread starts, so every thread leaves them to the signalfd.
    if (pthread_sigmask(SIG_BLOCK, &stops, nullptr) != 0) {
        throw lastError("pthread_sigmask");
    }
    const int stopped = signalfd(-1, &stops, SFD_CLOEXEC);
    if (stopped < 0) {
        throw lastError("signalfd");
    }
    const std::filesystem::path settings = config.configDir / opensu::settings::settingsFile;
    std::filesystem::create_directories(config.configDir);
    const int watch = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
    if (watch < 0 ||
        inotify_add_watch(watch, config.configDir.c_str(), IN_CLOSE_WRITE | IN_MOVED_TO) < 0) {
        throw lastError("inotify");
    }

    std::optional<opensu::gamepad::PadServiceLock> lock{
        std::in_place, config.runtimeDir / opensu::gamepad::padServiceLockFile};
    opensu::gamepad::EvdevPads pads{inputs, std::nullopt, opensu::gamepad::OwnVirtualPads::Skip,
                                    opensu::gamepad::PadReader::Service};
    opensu::gamepad::PadCalibrations applied;
    applyCalibrations(pads, settings, applied);
    static_cast<void>(pads.hold({}, opensu::gamepad::WiiRemoteHold::AsPads));
    lucent::info("pads", "serving the pads in {}", inputs.string());

    for (;;) {
        std::array<pollfd, 2> fds{pollfd{stopped, POLLIN, 0}, pollfd{watch, POLLIN, 0}};
        if (::poll(fds.data(), fds.size(), -1) < 0 && errno != EINTR) {
            throw lastError("poll");
        }
        if ((static_cast<unsigned>(fds[0].revents) & unsigned{POLLIN}) != 0U) {
            break;
        }
        if ((static_cast<unsigned>(fds[1].revents) & unsigned{POLLIN}) != 0U) {
            std::array<char, 4096> buffer{};
            bool changed = false;
            const ssize_t got = ::read(watch, buffer.data(), buffer.size());
            for (ssize_t at = 0; at < got;) {
                const auto* change = reinterpret_cast<const inotify_event*>(buffer.data() + at);
                changed = changed || (change->len > 0 && std::string_view{change->name} ==
                                                             opensu::settings::settingsFile);
                at += static_cast<ssize_t>(sizeof(inotify_event) + change->len);
            }
            if (changed) {
                applyCalibrations(pads, settings, applied);
            }
        }
    }
    lucent::info("pads", "stopping: the pads go back to their drivers");
    // Before the pads go, so the shell finds them its own again when their service pads leave.
    lock.reset();
    ::close(watch);
    ::close(stopped);
}

} // namespace

int main(int argc, char** argv) try {
    std::filesystem::path inputs{"/dev/input"};
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg{argv[i]};
        if (arg == "--help" || arg == "-h") {
            std::fwrite(usage.data(), 1, usage.size(), stdout);
            return 0;
        }
        if (arg == "--inputs" && i + 1 < argc) {
            inputs = argv[++i];
            continue;
        }
        std::fwrite(usage.data(), 1, usage.size(), stderr);
        return 1;
    }
    serve(inputs);
    return 0;
} catch (const std::exception& error) {
    lucent::error("pads", "{}", error.what());
    return 1;
}
