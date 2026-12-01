// dolphin_config — Dolphin's launch rule: its pad settings bound to the virtual pads for a launch
// Painted Wall starts. Dolphin binds a slot to a device by `Device = <source>/<n>/<name>`, `n`
// counting devices of that source and name, in `GCPadNew.ini [GCPadN]`, `WiimoteNew.ini [WiimoteN]`
// and the
// `[Profile]` of a per-game profile (`GameSettings/<ID>.ini [Controls] PadProfileN` or
// `WiimoteProfileN`, a name under `Profiles/GCPad` or `Profiles/Wiimote`, or a folder of them). A
// slot or profile on an SDL pad is moved to the Nth virtual pad, its mappings kept; a GameCube one
// on anything else (keyboard and mouse) gets a standard GameCube pad there. For a Wii game with
// real remotes here (`LaunchSetup::realWiiRemotes`) each real remote's slot is kept, one Painted
// Wall made emulated is real again (its `PaintedWall/Real Remote` note) and slot 1 is real when
// none is, with continuous scanning on. Without them slot 1 and every slot with a remote are
// emulated, a real one noted. An emulated slot gets the game's remote (`wii_controls`) at every
// launch, since the slot is shared by every Wii game; a player's per-game profile, which Dolphin
// reads instead, is only moved. Analytics' permission prompt, the NKit warning and, for a Wii game,
// Bluetooth passthrough are off.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "emulator_launch_config.hpp"
#include "wii_controls.hpp"

namespace paintedwall::library {

/// The catalog's Dolphin.
inline constexpr std::string_view dolphinId{"dolphin"};
/// The pads and Wii Remotes Dolphin emulates.
inline constexpr int dolphinSlots{4};

/// What a Dolphin controller section emulates.
enum class DolphinController : std::uint8_t {
    GameCube,
    WiiRemote,
};

/// `ini` with `[section]`, a `controller` slot, bound to the `player`th virtual pad (from 1); a Wii
/// Remote slot made `remote` whatever it was on, or without one left as it is when not on SDL.
[[nodiscard]] std::string dolphinSlotSettings(std::string_view ini, std::string_view section,
                                              DolphinController controller, int player,
                                              const WiiRemote* remote);

/// Those files as the launch reads them; none when the game reads the pads themselves.
[[nodiscard]] std::vector<SettingsWrite> dolphinWrites(const LaunchSetup& setup);

} // namespace paintedwall::library
