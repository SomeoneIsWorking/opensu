// screen_sound — the sound output of the screen openSU shows on (`audio::screenSinkOf` over the
// shown DRM screen and PipeWire's cards and sinks), read every few seconds off the loop, and each
// second for a while after the screen was swapped or lit, whose sink comes seconds later, so
// openSU's own sound and the games it starts play where the picture is. The player can choose
// another sink for a screen (Settings › Audio), kept by the screen's EDID identity. A screen with
// no sound now leaves the system default playing, and says so once.
#pragma once

#include <chrono>
#include <functional>
#include <future>
#include <optional>
#include <string>
#include <vector>

#include "audio/screen_sink.hpp"
#include "audio/volume_backend.hpp"
#include "display/panel.hpp"
#include "observe/observable.hpp"
#include "preferences.hpp"

namespace opensu::app {

class ScreenSound {
  public:
    /// How often the screen and its sink are read again.
    static constexpr std::chrono::seconds interval{10};
    /// The same while a screen just swapped or lit settles, and how long that lasts.
    static constexpr std::chrono::seconds settlingInterval{1};
    static constexpr std::chrono::seconds settling{12};

    /// The shown screen and its sound as last read, with the sinks there are to choose from.
    struct Reading {
        std::string connector;
        std::string monitorName;
        /// `display::DrmScreen::identity`, which a chosen sink is kept by.
        std::string identity;
        std::optional<audio::ScreenSink> sink;
        std::vector<audio::NamedSink> sinks;

        bool operator==(const Reading&) const = default;
    };

    /// The screen shown now; `display::shownScreen` outside tests.
    using ScreenReader = std::function<std::optional<display::DrmScreen>()>;

    /// Runs `pactl` through `run`; the chosen sinks are `preferences`' `screenSinks`.
    ScreenSound(audio::Runner run, Preferences& preferences,
                ScreenReader shown = display::shownScreen);
    ScreenSound(const ScreenSound&) = delete;
    ScreenSound& operator=(const ScreenSound&) = delete;
    ScreenSound(ScreenSound&&) = delete;
    ScreenSound& operator=(ScreenSound&&) = delete;
    ~ScreenSound();

    /// Starts a read when one is due and takes the last one when done; `lit` is whether the screen
    /// is on. Returns whether that read found another screen shown.
    bool poll(std::chrono::steady_clock::time_point now, bool lit);
    /// The picture moved to another screen at `now`: its sound is looked for sooner.
    void screenSwapped(std::chrono::steady_clock::time_point now) noexcept {
        settlesUntil_ = now + settling;
    }

    /// The last reading; none before the first one and while no screen is shown.
    [[nodiscard]] const std::optional<Reading>& reading() const noexcept {
        return reading_.get();
    }
    /// The same to watch; the sink chosen is the settings' (`Preferences::observed`).
    [[nodiscard]] const observe::Observable<std::optional<Reading>>& observed() const noexcept {
        return reading_;
    }
    /// The sink chosen for the shown screen; empty while it follows the screen.
    [[nodiscard]] std::string chosen() const;
    /// Makes `sink` the shown screen's, or with an empty one has it follow the screen again; kept
    /// in the settings. Empty when done, else why not.
    std::string choose(const std::string& sink);
    /// Where openSU's sound plays: the chosen sink while it is there, else the screen's own while
    /// it has sound; none for the system default.
    [[nodiscard]] std::optional<audio::NamedSink> target() const;
    /// What Settings › Audio says of the shown screen's sound; empty with no screen.
    [[nodiscard]] std::string summary() const;

    /// SDL's name for the target, or empty for the system default.
    [[nodiscard]] std::string deviceName() const;
    /// For a game openSU starts: `PIPEWIRE_NODE` and `PULSE_SINK` naming `chosen`, the sink set for
    /// the game, while it is there, else the target; none for the system default.
    [[nodiscard]] std::vector<std::string> environment(const std::string& chosen = {}) const;

  private:
    [[nodiscard]] std::optional<Reading> read() const;
    /// Returns whether `next` is of another screen.
    bool adopt(std::optional<Reading> next);
    void logTarget() const;

    audio::Runner run_;
    Preferences& preferences_;
    ScreenReader shown_;
    observe::Observable<std::optional<Reading>> reading_;
    std::future<std::optional<Reading>> pending_;
    std::chrono::steady_clock::time_point lastRead_{};
    std::chrono::steady_clock::time_point settlesUntil_{};
    bool readOnce_{false};
    bool lit_{true};
};

} // namespace opensu::app
