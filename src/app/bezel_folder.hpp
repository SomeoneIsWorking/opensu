// bezel_folder — the player's own overlays, pictures drawn around a game's (`video.bezel`): every
// PNG under `<data>/opensu/overlays/bezels/`, packs unpacked there with their folders as they are.
// A value names one picture, or a folder ending in '/' whose pictures are named like the games, as
// Bezel Project packs are. The runner puts the game in the picture's transparent hole.
#pragma once

#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

#include "library/shader_pack.hpp"
#include "library/visual_presets.hpp"
#include "settings/video_settings.hpp"

namespace opensu::app {

/// Where the overlays are, beside the visual presets' art; empty when `looks` has no folder.
[[nodiscard]] std::filesystem::path bezelRoot(const library::roms::VisualPresets& looks);

/// Every overlay under `root`, by folder then name, as the picker's tree takes them.
[[nodiscard]] std::vector<library::roms::ShaderPreset> bezelsIn(const std::filesystem::path& root);

/// The frame `value` stands for around the game in the file `rom`; nothing for none, one that is
/// gone, or a folder without a picture named like `rom`.
[[nodiscard]] std::optional<settings::FrameArt> bezelFor(std::string_view value,
                                                         const std::filesystem::path& root,
                                                         const std::filesystem::path& rom);

} // namespace opensu::app
