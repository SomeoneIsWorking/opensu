#include "achievement_console.hpp"

#include <algorithm>
#include <array>

#include <rc_consoles.h>

namespace opensu::achievements {
namespace {

struct SystemConsole {
    std::string_view system;
    std::uint32_t console;
};

constexpr std::array consoles{
    SystemConsole{"nes", RC_CONSOLE_NINTENDO},
    SystemConsole{"snes", RC_CONSOLE_SUPER_NINTENDO},
    SystemConsole{"gb", RC_CONSOLE_GAMEBOY},
    SystemConsole{"gbc", RC_CONSOLE_GAMEBOY_COLOR},
    SystemConsole{"gba", RC_CONSOLE_GAMEBOY_ADVANCE},
    SystemConsole{"n64", RC_CONSOLE_NINTENDO_64},
    SystemConsole{"nds", RC_CONSOLE_NINTENDO_DS},
    SystemConsole{"n3ds", RC_CONSOLE_NINTENDO_3DS},
    SystemConsole{"gc", RC_CONSOLE_GAMECUBE},
    SystemConsole{"wii", RC_CONSOLE_WII},
    SystemConsole{"psx", RC_CONSOLE_PLAYSTATION},
    SystemConsole{"ps2", RC_CONSOLE_PLAYSTATION_2},
    SystemConsole{"psp", RC_CONSOLE_PSP},
    SystemConsole{"dreamcast", RC_CONSOLE_DREAMCAST},
    SystemConsole{"megadrive", RC_CONSOLE_MEGA_DRIVE},
    SystemConsole{"mastersystem", RC_CONSOLE_MASTER_SYSTEM},
    SystemConsole{"gamegear", RC_CONSOLE_GAME_GEAR},
    SystemConsole{"segacd", RC_CONSOLE_SEGA_CD},
    SystemConsole{"sega32x", RC_CONSOLE_SEGA_32X},
    SystemConsole{"pcengine", RC_CONSOLE_PC_ENGINE},
    SystemConsole{"ngpc", RC_CONSOLE_NEOGEO_POCKET},
    SystemConsole{"wonderswancolor", RC_CONSOLE_WONDERSWAN},
    SystemConsole{"atari2600", RC_CONSOLE_ATARI_2600},
    SystemConsole{"atari7800", RC_CONSOLE_ATARI_7800},
    SystemConsole{"atarilynx", RC_CONSOLE_ATARI_LYNX},
    SystemConsole{"arcade", RC_CONSOLE_ARCADE},
};

} // namespace

std::optional<std::uint32_t> achievementConsole(std::string_view system) {
    const auto* const found = std::ranges::find(consoles, system, &SystemConsole::system);
    return found == consoles.end() ? std::nullopt : std::optional{found->console};
}

} // namespace opensu::achievements
