// volume_control — the volume shortcuts and the on-screen display. Applies the volume actions
// (up, down, mute) to the system mixer through `audio::SystemVolume` and shows every change,
// whoever made it, once, but those of a row the player moves, which shows them itself. The
// desktop's or Gamescope's media keys change the mixer on their own; openSU sees those only by
// watching the mixer, so the two never step twice. On a desktop that draws its own volume display
// (Plasma, GNOME) openSU, an app there, leaves the display to it; as the login session, where
// nothing else draws one, it always shows its own.
#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "audio/system_volume.hpp"
#include "config/config.hpp"
#include "input/shortcuts.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

class VolumeControl {
  public:
    struct Hooks {
        /// Shows the volume on screen.
        std::function<void(const audio::VolumeState&)> show;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Does the action on the TV; false when the volume here is the one to change. None on a
        /// machine that reaches no TV.
        std::function<bool(input::Action)> onTv{};
    };

    /// The mixer found on this machine: `wpctl`, else `pactl`; Android's AudioManager there. With
    /// `readOnly` nothing is written to it, for runs that must not touch the player's volume.
    [[nodiscard]] static std::unique_ptr<audio::VolumeBackend> detect(const config::Config& config,
                                                                      bool readOnly);

    /// Whether the desktop draws its own volume display, so openSU's stays hidden: openSU is an
    /// app (not `loginSession`) on a desktop named in `XDG_CURRENT_DESKTOP` (`currentDesktop`)
    /// as KDE or GNOME.
    [[nodiscard]] static bool desktopShowsVolume(bool loginSession,
                                                 std::string_view currentDesktop) noexcept;

    /// Runs the mixer's programs (`wpctl`, `pactl`) and captures what they print.
    [[nodiscard]] static audio::Runner mixerRunner();

    VolumeControl(std::unique_ptr<audio::VolumeBackend> backend, Hooks hooks);

    [[nodiscard]] audio::SystemVolume& system() noexcept {
        return volume_;
    }
    [[nodiscard]] const audio::SystemVolume& system() const noexcept {
        return volume_;
    }

    /// Does a volume action; the others are not its.
    void act(input::Action action);
    /// Sets the volume from a slider the player moves, which shows it, so the display stays away.
    /// Empty on success, else why not.
    std::string setPercent(int percent);
    /// Mutes or unmutes from a switch the player flips, likewise.
    std::string toggleMute();
    /// The volume is that of the output sound plays on, by its PipeWire name; empty for the system
    /// default. Another output's volume is not a change to show.
    void follow(const std::string& sink);
    /// Watches the mixer for changes made elsewhere.
    void poll(std::chrono::steady_clock::time_point now) {
        volume_.poll(now);
    }

  private:
    audio::SystemVolume volume_;
    Hooks hooks_;
    /// The change being made is a row's own.
    bool fromRow_{false};
    observe::Subscription shown_;
};

} // namespace opensu::app
