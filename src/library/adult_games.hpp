// adult_games — whether this build finds adult-only games in the stores' public lists and searches:
// the store openSU came from decides it, and Google Play forbids sexual content.
#pragma once

#include <cstdint>

namespace opensu::library {

enum class AdultGames : std::uint8_t {
    Shown,
    LeftOut,
};

/// What the store this build is for allows: everything, but for Google Play's.
[[nodiscard]] AdultGames adultGames();

} // namespace opensu::library
