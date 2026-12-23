// achievement_console — the console RetroAchievements lists a system's games under.
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace opensu::achievements {

/// RetroAchievements' number for the console of the ES-DE system `system`; nothing for one it has
/// no games for.
[[nodiscard]] std::optional<std::uint32_t> achievementConsole(std::string_view system);

} // namespace opensu::achievements
