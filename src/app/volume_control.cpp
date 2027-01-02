#include "volume_control.hpp"

#include "launch/command.hpp"

namespace opensu::app {

audio::Runner VolumeControl::mixerRunner() {
    return [](const std::string& program,
              const std::vector<std::string>& args) -> std::optional<audio::CommandOutput> {
        const std::optional<launch::Captured> out = launch::runCaptured(program, args);
        if (!out) {
            return std::nullopt;
        }
        return audio::CommandOutput{out->status, out->output};
    };
}

bool VolumeControl::desktopShowsVolume(bool loginSession,
                                       std::string_view currentDesktop) noexcept {
    if (loginSession) {
        return false;
    }
    // A colon-separated list, "KDE" or "ubuntu:GNOME".
    while (!currentDesktop.empty()) {
        const std::size_t colon = currentDesktop.find(':');
        const std::string_view name = currentDesktop.substr(0, colon);
        if (name == "KDE" || name == "GNOME") {
            return true;
        }
        if (colon == std::string_view::npos) {
            break;
        }
        currentDesktop.remove_prefix(colon + 1);
    }
    return false;
}

VolumeControl::VolumeControl(std::unique_ptr<audio::VolumeBackend> backend, Hooks hooks)
    : volume_{std::move(backend)}, hooks_{std::move(hooks)} {
    // The volume at start is not a change to show.
    volume_.refresh();
    shown_ = volume_.observed().subscribe([this](const std::optional<audio::VolumeState>& now) {
        if (now && !fromRow_) {
            hooks_.show(*now);
        }
    });
}

std::string VolumeControl::setPercent(int percent) {
    fromRow_ = true;
    std::string refused = volume_.setPercent(percent);
    fromRow_ = false;
    return refused;
}

void VolumeControl::follow(const std::string& sink) {
    fromRow_ = true;
    volume_.follow(sink);
    fromRow_ = false;
}

std::string VolumeControl::toggleMute() {
    fromRow_ = true;
    std::string refused = volume_.toggleMute();
    fromRow_ = false;
    return refused;
}

void VolumeControl::act(input::Action action) {
    if (hooks_.onTv && hooks_.onTv(action)) {
        return;
    }
    const std::optional<audio::VolumeState> before = volume_.state();
    std::string refused;
    switch (action) {
    case input::Action::VolumeUp:
        refused = volume_.step(audio::volumeStep);
        break;
    case input::Action::VolumeDown:
        refused = volume_.step(-audio::volumeStep);
        break;
    case input::Action::VolumeMute:
        refused = volume_.toggleMute();
        break;
    default:
        return;
    }
    if (!refused.empty()) {
        hooks_.say(refused, true);
    } else if (volume_.state() && volume_.state() == before) {
        // A step at 0 or 100 changes nothing, yet the press still shows where the volume is.
        hooks_.show(*volume_.state());
    }
}

} // namespace opensu::app
