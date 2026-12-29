// pad_shown_setting — Controllers › Controller the game sees: an Xbox pad, or a PlayStation one for
// a game that reads that pad's motion itself, kept at any layer like the other layered settings.
#pragma once

#include <string_view>

#include "setting_layers.hpp"
#include "setting_schema.hpp"

namespace opensu::settings {

inline constexpr std::string_view padShownKey = "pad.shown";

/// Declares Controller the game sees.
void declarePadShown(Schema& schema);

/// Whether the game where `keys` look is to see a PlayStation pad.
[[nodiscard]] bool showsPlayStationPad(const SettingLayers& layers, const LayerKeys& keys);

} // namespace opensu::settings
