// game_folder — the player's games folders: what a folder holds as games, read again on every
// library reload, so a file that goes takes its game with it. Windows: the `.lnk` and `.url`
// shortcuts in it and one `.exe` of each immediate subfolder. Linux: its `.desktop` entries and
// programs, and one program of each immediate subfolder, a Windows `.exe` among them (run under
// Wine). macOS: its `.app` bundles and those one subfolder down. A game is named by its shortcut,
// else by the clues around its file (`identify::cluesOf`). Nothing is kept: an entry's id comes
// from the path it was found at, so hiding it, its last played and its cover outlive the scan.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "own_games.hpp"

namespace opensu::library::folder {

/// Whose files a folder is read for.
enum class Host : std::uint8_t { Windows, Linux, Mac };

/// The OS this build runs on.
[[nodiscard]] Host thisHost() noexcept;

/// The id a game found at `found` keeps: FNV-1a of the path, which no run or build changes.
[[nodiscard]] std::string idOf(const std::filesystem::path& found);

/// Whether `name`, a shortcut's or a program's, is not a game: an installer or uninstaller, a
/// redistributable, a crash reporter, an updater, anti-cheat, or a store client that only starts
/// other games. A word that is also a game's ("Crash Bandicoot") does not count alone.
[[nodiscard]] bool notAGame(std::string_view name);

/// The `.desktop` key naming the art an entry shows (`own::Entry::boxArt`).
inline constexpr std::string_view boxArtKey = "X-OpenSU-BoxArt";
/// The keys of a port: what its Play shows, the games it holds, and the most players of its own
/// online game. An `.app` states them in its Info.plist.
inline constexpr std::string_view portLabelKey = "X-OpenSU-Label";
inline constexpr std::string_view portGamesKey = "X-OpenSU-Games";
inline constexpr std::string_view portOnlineKey = "X-OpenSU-Online";
/// The file a game describes its mods in (sdk/port/mods.schema.json), found as the pictures are.
inline constexpr std::string_view modsKey = "X-OpenSU-Mods";
/// The keys naming the package's own pictures, absolute or relative to its program's folder; an
/// `.app` states them too, relative to its Resources.
inline constexpr std::string_view coverKey = "X-OpenSU-Cover";
inline constexpr std::string_view wideKey = "X-OpenSU-Wide";
inline constexpr std::string_view logoKey = "X-OpenSU-Logo";
/// A longer label is left out.
inline constexpr std::size_t portLabelMost = 24;
/// The key's spelling in entries written while the project was named Painted Wall.
inline constexpr std::string_view formerBoxArtKey = "X-PaintedWall-BoxArt";

/// Whether `file` is a shortcut, `.lnk`, `.url` or `.desktop`, as `shortcutEntry` reads them.
[[nodiscard]] bool isShortcut(const std::filesystem::path& file);

/// The game shortcut `file` starts; nothing when it starts no game or what it names is not there.
[[nodiscard]] std::optional<own::Entry> shortcutEntry(const std::filesystem::path& file);

/// The program a shortcut's `command` runs: its first word past `env` and the `NAME=value` words
/// `env` takes; empty when there is none.
[[nodiscard]] std::filesystem::path programOf(const std::vector<std::string>& command);

/// The player's own `.desktop` entries: `<xdgDataHome>/applications`.
[[nodiscard]] std::filesystem::path applicationsOf(const std::filesystem::path& xdgDataHome);

/// What the `.desktop` entries in `applications` start, each read as `shortcutEntry` reads one;
/// none when it cannot be read.
[[nodiscard]] std::vector<own::Entry> applicationEntries(const std::filesystem::path& applications);

/// Where Flatpak exports its apps' `.desktop` entries and icons: the player's installs under
/// `xdgDataHome`, then the system's.
[[nodiscard]] std::vector<std::filesystem::path>
flatpakExports(const std::filesystem::path& xdgDataHome);

/// The installed Flatpaks that are games, from the `applications` of `exports`: an entry in the
/// Game category and not the Emulator one that is no store client or launcher (`notAGame`) or has a
/// `Gamepad` action, which then starts it, each with origin `Folder` and started as its entry says;
/// an app installed twice, as the first export lists it.
[[nodiscard]] std::vector<own::Entry>
flatpakGames(const std::vector<std::filesystem::path>& exports);

/// The game whose own folder `folder` is, by the program in it that stands for it; nothing when it
/// holds none.
[[nodiscard]] std::optional<own::Entry> gameIn(const std::filesystem::path& folder,
                                               Host host = thisHost());

/// The games in `folder`, each with origin `Folder`; none when it cannot be read.
[[nodiscard]] std::vector<own::Entry> scan(const std::filesystem::path& folder,
                                           Host host = thisHost());

} // namespace opensu::library::folder
