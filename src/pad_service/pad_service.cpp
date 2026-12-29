#include "pad_service.hpp"

#include <array>
#include <cerrno>
#include <string_view>
#include <system_error>
#include <utility>

#include <poll.h>
#include <sys/inotify.h>

#include "lucent/log.h"
#include "settings/game_settings_store.hpp"
#include "settings/keyboard_setting.hpp"
#include "settings/pad_calibration_setting.hpp"
#include "settings/rumble_settings.hpp"

namespace opensu::pad_service {
namespace {

std::system_error lastError(const char* what) {
    return std::system_error{errno, std::generic_category(), what};
}

bool readable(const pollfd& fd) {
    return (static_cast<unsigned>(fd.revents) & unsigned{POLLIN}) != 0U;
}

} // namespace

PadService::PadService(const std::filesystem::path& inputs, const std::filesystem::path& directory)
    : lock_{directory}, watch_{inotify_init1(IN_CLOEXEC | IN_NONBLOCK)},
      pads_{inputs, std::nullopt, gamepad::OwnVirtualPads::Skip, gamepad::PadReader::Service,
            directory} {
    if (watch_.get() < 0) {
        throw lastError("inotify_init1");
    }
    watchSettings();
    applySettings();
    static_cast<void>(pads_.hold({}, gamepad::WiiRemoteHold::AsPads, gamepad::KeptPads::Unseen,
                                 gamepad::PadShown::Xbox));
    lucent::info("pads", "serving the pads in {}", inputs.string());
}

void PadService::watchSettings() {
    if (watched_ >= 0) {
        inotify_rm_watch(watch_.get(), watched_);
        watched_ = -1;
    }
    configDir_ = SeatUser::configDir();
    // Only the seat's user borrows the controllers.
    pads_.setSessionUser(SeatUser::uid().value_or(static_cast<uid_t>(-1)));
    awaitingFolder_ = false;
    if (!configDir_) {
        lucent::info("pads", "no one at the seat: the pads keep the default settings");
        return;
    }
    watched_ = inotify_add_watch(watch_.get(), configDir_->c_str(), IN_CLOSE_WRITE | IN_MOVED_TO);
    if (watched_ < 0 && errno == ENOENT) {
        awaitingFolder_ = true;
        watched_ = inotify_add_watch(watch_.get(), configDir_->parent_path().c_str(),
                                     IN_CREATE | IN_MOVED_TO | IN_ONLYDIR);
    }
    if (watched_ < 0) {
        lucent::warn("pads", "cannot watch {}: {}", configDir_->string(),
                     std::generic_category().message(errno));
    }
}

void PadService::applySettings() {
    gamepad::PadCalibrations calibrations;
    int rumble = settings::rumbleDefault;
    if (configDir_) {
        calibrations = settings::readPadCalibrations(*configDir_ / settings::settingsFile);
        const settings::GameSettingsStore store{*configDir_ / settings::gameSettingsFile};
        rumble = settings::resolveRumble(store.load(), settings::LayerKeys{});
    }
    if (calibrations != calibrations_) {
        lucent::info("pads", "{} pads calibrated", calibrations.size());
        calibrations_ = calibrations;
        pads_.setCalibrations(std::move(calibrations));
    }
    if (rumble != rumble_) {
        lucent::info("pads", "the pads rumble at {}%", rumble);
        rumble_ = rumble;
        pads_.setRumbleStrength(rumble);
    }
}

bool PadService::settingsChanged() {
    std::array<char, 4096> buffer{};
    bool changed = false;
    for (;;) {
        const ssize_t got = ::read(watch_.get(), buffer.data(), buffer.size());
        if (got <= 0) {
            return changed;
        }
        for (ssize_t at = 0; at < got;) {
            inotify_event change{};
            std::copy_n(buffer.data() + at, sizeof(change), reinterpret_cast<char*>(&change));
            const std::string_view name{change.len > 0 ? buffer.data() + at + sizeof(change) : ""};
            if (awaitingFolder_) {
                changed = changed || (configDir_ && name == configDir_->filename().string());
            } else {
                changed =
                    changed || name == settings::settingsFile || name == settings::gameSettingsFile;
            }
            at += static_cast<ssize_t>(sizeof(inotify_event) + change.len);
        }
    }
}

void PadService::run(int stopped) {
    for (;;) {
        std::array<pollfd, 3> fds{pollfd{stopped, POLLIN, 0}, pollfd{seat_.fd(), POLLIN, 0},
                                  pollfd{watch_.get(), POLLIN, 0}};
        if (::poll(fds.data(), fds.size(), -1) < 0 && errno != EINTR) {
            throw lastError("poll");
        }
        if (readable(fds[0])) {
            break;
        }
        bool rewatch = false;
        if (readable(fds[1])) {
            seat_.clear();
            rewatch = SeatUser::configDir() != configDir_;
        }
        if (readable(fds[2]) && settingsChanged()) {
            rewatch = rewatch || awaitingFolder_;
            applySettings();
        }
        if (rewatch) {
            watchSettings();
            applySettings();
        }
    }
    lucent::info("pads", "stopping: the pads go back to their drivers");
}

} // namespace opensu::pad_service
