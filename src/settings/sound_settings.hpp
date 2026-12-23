// sound_settings — a game's sound, kept at any layer like the other layered settings: Play through
// (the output it plays on, by its PipeWire sink; none for where openSU's own sound plays), its
// Volume, and what it does When another game is in front.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "setting_layers.hpp"
#include "setting_schema.hpp"

namespace opensu::settings {

inline constexpr std::string_view soundOutputKey = "sound.output";
inline constexpr std::string_view volumeKey = "sound.volume";
inline constexpr std::string_view behindKey = "game.background";

/// What a game does while another one is in front.
enum class Behind : std::uint8_t { Plays, Silent, Paused };

/// Volume and When another game is in front.
void declareGameSound(Schema& schema);

/// The volume where `keys` look, in percent.
[[nodiscard]] int resolveVolume(const SettingLayers& layers, const LayerKeys& keys);
/// The level a volume of `percent` plays at, on the curve the desktop's sliders use.
[[nodiscard]] float levelOf(int percent) noexcept;
/// What a game does behind another where `keys` look; with nothing kept a ROM game pauses and any
/// other, which may be online or watched by its launcher, only falls silent.
[[nodiscard]] Behind resolveBehind(const SettingLayers& layers, const LayerKeys& keys);

/// Play through, its choices the outputs there are now: a sink's name and how it reads.
[[nodiscard]] Setting soundOutputSetting(std::vector<SettingChoice> outputs);

/// The sink chosen where `keys` look; empty for openSU's own.
[[nodiscard]] std::string resolveSoundOutput(const SettingLayers& layers, const LayerKeys& keys);

} // namespace opensu::settings
