// idle_times — the times offered in Settings until openSU does something by itself with what nobody
// touches: a saved time shown as the nearest one offered, and how those of an idle game read.
#pragma once

#include <array>
#include <span>
#include <string>

namespace opensu::app {

/// The minutes offered until an idle game is suspended; 0 for never.
inline constexpr std::array<int, 6> idleGameTimes{10, 15, 30, 60, 120, 0};

/// The time of `offered`, rising with 0 for never last, nearest to the `saved` one, which the
/// settings file may hold as any other.
[[nodiscard]] int offeredTime(std::span<const int> offered, int saved);

[[nodiscard]] std::string idleGameLabel(int minutes);

} // namespace opensu::app
