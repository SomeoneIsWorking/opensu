// lutris_config — Lutris's folders and the values in its YAML files (`system.yml`,
// `runners/<runner>.yml`, `games/<config>.yml`), read only. Lutris writes them as plain nested
// mappings, one `key: value` a line, indented by spaces, a long value folded onto deeper lines;
// lists and flow styles are skipped.
#pragma once

#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace opensu::library::lutris {

/// Lutris's folders: `data` holds `pga.db` and its Wine builds; `config` its games' and runners'
/// YAML.
struct Folders {
    std::filesystem::path data;
    std::filesystem::path config;

    bool operator==(const Folders&) const = default;
};

/// `<data home>/lutris`, and `<config home>/lutris` for the YAML once that folder exists (where
/// newer Lutris keeps it), else the data folder.
[[nodiscard]] Folders foldersOf(const std::filesystem::path& xdgDataHome,
                                const std::filesystem::path& xdgConfigHome);

/// The Wine builds Lutris downloaded: `runners/wine/<name>`.
[[nodiscard]] std::filesystem::path wineDir(const std::filesystem::path& lutrisData);

/// The value at `keys`, each one mapping deeper (`{"system", "env", "GAMEID"}`), its quotes and
/// escapes read; empty when the file or the key is not there.
[[nodiscard]] std::string configValue(const std::filesystem::path& file,
                                      std::initializer_list<std::string_view> keys);

/// The keys and values directly under `keys`, in the file's order; nothing when the file or the
/// mapping is not there.
[[nodiscard]] std::vector<std::pair<std::string, std::string>>
configMapping(const std::filesystem::path& file, std::initializer_list<std::string_view> keys);

/// A game's own config, `games/<configpath>.yml`, by `configpath` in `pga.db`.
[[nodiscard]] std::filesystem::path gameConfig(const std::filesystem::path& lutrisConfig,
                                               std::string_view configpath);

} // namespace opensu::library::lutris
