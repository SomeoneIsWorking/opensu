// rpcs3_config — RPCS3's launch rule: its input profiles and `GuiConfigs/CurrentSettings.ini` set
// for a launch Painted Wall starts. The welcome dialog, which opens even with `--no-gui` and takes
// a mouse to close, is off. RPCS3's SDL handler binds a player by name, `Device: <SDL name> <k>`, k
// counting pads of that name from 1, and a launch lets SDL see only the virtual pads, so player N
// plays `Xbox 360 Controller N`: an SDL player keeps its mappings with only `Device` retargeted;
// player 1, or any player on another handler (keyboard, evdev, a DualShock read over hidraw), is
// given RPCS3's own SDL layout. Every profile under `input_configs/<folder>/` is bound, and
// `global/Default.yml`, which RPCS3 falls back to, is made when the player has none.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "emulator_launch_config.hpp"

namespace paintedwall::library {

/// The catalog's RPCS3.
inline constexpr std::string_view rpcs3Id{"rpcs3"};
/// Its input profiles' root, and the fallback profile, under its settings folder.
inline constexpr std::string_view rpcs3InputConfigs{"input_configs"};
inline constexpr std::string_view rpcs3DefaultProfile{"input_configs/global/Default.yml"};
/// Its interface settings file under its settings folder.
inline constexpr std::string_view rpcs3GuiSettings{"GuiConfigs/CurrentSettings.ini"};
/// The players an input profile binds.
inline constexpr int rpcs3Players{7};

/// The input profile `yml` with its players bound to the virtual pads.
[[nodiscard]] std::string rpcs3PadProfile(std::string_view yml);

/// The interface settings `ini` with the welcome dialog off.
[[nodiscard]] std::string rpcs3GuiLaunchSettings(std::string_view ini);

/// The interface settings and, on the virtual pads, every input profile as the launch reads them.
[[nodiscard]] std::vector<SettingsWrite> rpcs3Writes(const LaunchSetup& setup);

} // namespace paintedwall::library
