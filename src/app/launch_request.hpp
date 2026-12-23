// launch_request — what a launch is asked with beside its game: the environment added to the
// game's own, the profile it plays as and who it is for. A launch held for saves or a download
// keeps it whole.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "settings/scaling_settings.hpp"

namespace opensu::app {

/// Who a launch is for.
enum class LaunchAudience : std::uint8_t {
    /// The player here, who sees the game on this screen.
    Player,
    /// A remote play guest playing it from here, which generates its own frames from the stream.
    RemoteGuest,
};

/// What Play on a game its openSU is playing asks that openSU for.
enum class RemoteSeat : std::uint8_t {
    /// The player is asked first, unless the profile has a seat there or that openSU lets this
    /// one control its games (`BusyHost`).
    Choose,
    /// A seat of its own beside the others, or the seat the profile has.
    Join,
    /// The seat of the game's player there (`PlayChoice::takeOver`).
    TakeOver,
};

struct LaunchRequest {
    /// Added to the game's own environment.
    std::vector<std::string> environment{};
    /// The profile it plays as.
    std::string profile{};
    LaunchAudience audience{LaunchAudience::Player};
    /// The screen of the remote guest it is started for, which the game sees as its own.
    std::optional<settings::ScreenSize> screen{};
    /// The words the game is started with to join a friend's, from Steam; empty for a plain start.
    std::vector<std::string> join{};
    /// For a game another openSU plays now.
    RemoteSeat seat{RemoteSeat::Choose};
};

} // namespace opensu::app
