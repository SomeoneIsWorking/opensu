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
    volume_.setListener(hooks_.show);
}

void VolumeControl::act(input::Action action) {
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
