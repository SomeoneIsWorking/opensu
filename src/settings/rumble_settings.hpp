// rumble_settings — Controls › Vibration strength: how strongly the controllers rumble in every
// game Painted Wall launches, in percent, kept at any layer like the other layered settings.
#pragma once

#include <string_view>

#include "setting_layers.hpp"
#include "setting_schema.hpp"

namespace paintedwall::settings {

inline constexpr std::string_view rumbleKey = "rumble.strength";
inline constexpr int rumbleDefault = 100;

/// Declares Vibration strength.
void declareRumble(Schema& schema);

/// The strength where `keys` look, in percent; the default for a value out of the range.
[[nodiscard]] int resolveRumble(const SettingLayers& layers, const LayerKeys& keys);

} // namespace paintedwall::settings
