// lutris_prefix — what Lutris leaves in a Wine prefix: it links its own DLLs (the DirectX extras,
// dxvk-nvapi) into `drive_c/windows`, which then break when Lutris goes. The files take the links'
// places, so a prefix openSU took over needs nothing of Lutris.
#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "game.hpp"

namespace opensu::library::lutris {

/// The prefixes the player's own `games` keep, each once: those Lutris had.
[[nodiscard]] std::vector<std::filesystem::path> prefixesOf(const std::vector<Game>& games);

/// Puts a copy of each file under `lutrisData` that `prefix` links to in the link's place; how
/// many. A link whose file is gone stays. `failure` says why it stopped early; the next call goes
/// on.
[[nodiscard]] std::size_t replaceLinks(const std::filesystem::path& prefix,
                                       const std::filesystem::path& lutrisData,
                                       std::string& failure);

} // namespace opensu::library::lutris
