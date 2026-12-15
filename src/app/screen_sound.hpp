// screen_sound — the sound output of the screen openSU shows on (`audio::screenSinkOf` over the
// shown DRM screen and PipeWire's cards and sinks), read every few seconds off the loop, so
// openSU's own sound and the games it starts play where the picture is. A screen with no sound now
// leaves the system default playing, and says so once.
#pragma once

#include <chrono>
#include <future>
#include <optional>
#include <string>
#include <vector>

#include "audio/screen_sink.hpp"
#include "audio/volume_backend.hpp"

namespace opensu::app {

class ScreenSound {
  public:
    /// How often the screen and its sink are read again.
    static constexpr std::chrono::seconds interval{10};

    /// The screen's sink as last read: the connector and what its sound is, if any.
    struct Reading {
        std::string connector;
        std::string monitorName;
        std::optional<audio::ScreenSink> sink;

        bool operator==(const Reading&) const = default;
    };

    /// Runs `pactl` through `run`.
    explicit ScreenSound(audio::Runner run);
    ScreenSound(const ScreenSound&) = delete;
    ScreenSound& operator=(const ScreenSound&) = delete;
    ScreenSound(ScreenSound&&) = delete;
    ScreenSound& operator=(ScreenSound&&) = delete;
    ~ScreenSound();

    /// Starts a read when one is due and takes the last one when done; true when what the screen
    /// plays on changed.
    bool poll(std::chrono::steady_clock::time_point now);

    /// SDL's name for the screen's sink, or empty for the system default.
    [[nodiscard]] std::string deviceName() const;
    /// For a game openSU starts: `PIPEWIRE_NODE` and `PULSE_SINK` naming the screen's sink; none
    /// while it has no sound.
    [[nodiscard]] std::vector<std::string> environment() const;

  private:
    [[nodiscard]] std::optional<Reading> read() const;
    void adopt(std::optional<Reading> reading);

    audio::Runner run_;
    std::optional<Reading> reading_;
    std::future<std::optional<Reading>> pending_;
    std::chrono::steady_clock::time_point lastRead_{};
    bool readOnce_{false};
};

} // namespace opensu::app
