// launch — how far a launch has got before its game shows a window.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>

namespace opensu::launch {

struct LaunchProgress {
    enum class Stage : std::uint8_t {
        /// The Steam client is still signing in.
        WaitingForSteam,
        /// Steam is downloading an update it must apply first.
        Updating,
        /// Steam is downloading a game that was not installed.
        Installing,
        /// Asked to start; nothing of the game runs yet.
        Starting,
        /// Steam or the game's launcher is working through its launch, at `task`.
        Preparing,
        /// The game runs but has no window yet.
        Loading,
        /// The game runs and shows no picture between two of its windows, or as it ends.
        BetweenWindows,
        /// The game has closed and its launcher is finishing.
        Closing,
        /// The game has shown no picture for long; `task` is the last its log says.
        Quiet,
        /// The player cancelled; Steam is letting go of the launch.
        Cancelling,
    };

    Stage stage{Stage::Starting};
    /// How far through the download, 0 to 1. Updating and Installing only.
    double fraction{0.0};
    /// The words for its current launch task, or its log's. Preparing and Quiet only.
    std::string task;

    bool operator==(const LaunchProgress&) const = default;
};

/// One line for the player: "Updating · 42%".
[[nodiscard]] std::string describe(const LaunchProgress& progress);

/// How long a running game may show no picture before the player reads what its log says.
inline constexpr std::chrono::seconds quietAfter{60};

/// How a game that has shown no picture for `waited` gets on: `before`, then `Quiet` with the last
/// line of `log`.
[[nodiscard]] LaunchProgress awaitedPicture(std::chrono::milliseconds waited,
                                            const std::filesystem::path& log,
                                            LaunchProgress::Stage before);

} // namespace opensu::launch
