// game_fixes — GE-Proton's per-game fixes as data, by store and umu id: what a launch gets, and
// what changes the prefix, which runs once in each. openSU's own Wine build carries them
// (`share/wine-opensu/fixes.json`); for a GE-Proton they are openSU's asset `game-fixes.json`, as
// Proton applies its own only to a launch that waits for the prefix's other games to end.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::library::game_fixes {

/// What a game's fix asks for, its store's defaults first.
struct Fix {
    /// "NAME=value" pairs, `WINEDLLOVERRIDES` among them when a DLL's order changes.
    std::vector<std::string> environment;
    /// What follows the game's own arguments.
    std::vector<std::string> arguments;
    /// Shell commands for the prefix: winetricks verbs and registry entries. They name the runner
    /// by the variables `applyOnce` sets, so another version of it changes nothing.
    std::string setup;
    /// What a launch does not apply, for the log.
    std::vector<std::string> left;
    /// The id protonfixes has the fix under: `gameId`, or its Steam app id.
    std::string id;

    bool operator==(const Fix&) const = default;
};

/// The fixes openSU's own Wine build at `root` carries, and the ones in openSU's `assetsDir`.
[[nodiscard]] std::filesystem::path carriedBy(const std::filesystem::path& root);
[[nodiscard]] std::filesystem::path shipped(const std::filesystem::path& assetsDir);

/// The fix `file` has for `gameId` from `store` (`gog`, `egs`; empty for a game of neither, which
/// gets umu's own fix, else Steam's), on a machine of `cores` logical cores. Empty when it has
/// none.
[[nodiscard]] Fix read(const std::filesystem::path& file, std::string_view store,
                       std::string_view gameId, unsigned cores);

/// The command that applies `setup` for `gameId` in `prefix` with the runner at `root` and marks it
/// done; it must run while nothing else does there, as winetricks waits for the prefix's Wine to
/// end. Empty when `setup` is, or is done there. False with `failure` when its script cannot be
/// written.
[[nodiscard]] bool applyOnce(const std::filesystem::path& root, const std::filesystem::path& prefix,
                             std::string_view gameId, const std::string& setup,
                             std::vector<std::string>& command, std::string& failure);

/// The same for a GE-Proton, whose own code applies the prefix's part of `fix`, copied files and
/// edited configs included: `umuRun` with `environment` (`wine::protonEnvironment` for the fix's id
/// and the prefix) and the game's `installFolder`.
[[nodiscard]] bool applyOnceThroughProton(const std::filesystem::path& umuRun,
                                          const std::vector<std::string>& environment,
                                          const std::filesystem::path& installFolder,
                                          const std::filesystem::path& prefix, const Fix& fix,
                                          std::vector<std::string>& command, std::string& failure);

} // namespace opensu::library::game_fixes
