// game_fixes — GE-Proton's per-game fixes as openSU's own Wine build carries them
// (`share/wine-opensu/fixes.json`, by store and umu id): what a launch gets, and the commands that
// change the prefix, which run once in each.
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
    /// What openSU does not apply, for the log.
    std::vector<std::string> left;

    bool operator==(const Fix&) const = default;
};

/// The fix the runner at `root` has for `gameId` from `store` (`gog`, `egs`; empty for a game of
/// no store), on a machine of `cores` logical cores. Empty when it has none.
[[nodiscard]] Fix read(const std::filesystem::path& root, std::string_view store,
                       std::string_view gameId, unsigned cores);

/// The command that applies `setup` for `gameId` in `prefix` with the runner at `root` and marks it
/// done; it must run while nothing else does there, as winetricks waits for the prefix's Wine to
/// end. Empty when `setup` is, or is done there. False with `failure` when its script cannot be
/// written.
[[nodiscard]] bool applyOnce(const std::filesystem::path& root, const std::filesystem::path& prefix,
                             std::string_view gameId, const std::string& setup,
                             std::vector<std::string>& command, std::string& failure);

} // namespace opensu::library::game_fixes
