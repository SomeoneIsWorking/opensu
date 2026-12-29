// save_build — a game's saves packed as Epic's cloud keeps them: a build like a game's own, its
// files one after the other in chunks of a megabyte, with its list named by when they were made.
// The formats are those egs-api-rs (https://github.com/AchetaGames/egs-api-rs, MIT) and
// EpicManifestParser (https://github.com/NotOfficer/EpicManifestParser, MIT) document.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace opensu::epic {

struct SaveBuild {
    std::string manifest;
    /// By the path each has beside the manifests' folder.
    std::vector<std::pair<std::string, std::string>> chunks;
};

/// `files` by path, `/`-separated. `owner` is the game's name and the account's id run together,
/// `made` the time the build is named by, and `place` the save folder as the catalogue spells it.
/// Throws std::runtime_error when they cannot be packed.
[[nodiscard]] SaveBuild packSaves(const std::vector<std::pair<std::string, std::string>>& files,
                                  const std::string& owner, const std::string& made,
                                  const std::string& place);

/// The hash Epic names a chunk by.
[[nodiscard]] std::uint64_t chunkHash(std::string_view bytes);

} // namespace opensu::epic
