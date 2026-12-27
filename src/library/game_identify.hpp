// game_identify — what the game file the player picked is, for Add a game's confirm card: its
// title, platform and the Steam app it matches. Clues on disk come first: a `steam_appid.txt`, a
// GOG `goggame-*.info`, a `.desktop` entry that starts the file, the folders around it, an .exe's
// version resource and the file's own name. Each is looked up in Steam's store search; the first
// whose name is one of the store's titles gives the canonical title and app id, else the best clue
// is the title.
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "own_games.hpp"

namespace opensu::library::identify {

/// Steam's store.
inline constexpr std::string_view steamStore = "https://store.steampowered.com";

/// One app of a store search.
struct StoreApp {
    std::string appId;
    std::string title;

    bool operator==(const StoreApp&) const = default;
};

/// Searches Steam's store for `term`; empty when nothing matched or the store was not reached.
using StoreSearch = std::function<std::vector<StoreApp>(const std::string& term)>;

/// A name the files give the game, and where it came from in words for the player.
struct Clue {
    std::string name;
    std::string from;

    bool operator==(const Clue&) const = default;
};

/// What the files around a game say about it.
struct Clues {
    /// Best first.
    std::vector<Clue> names;
    /// From a `steam_appid.txt` beside the file or in a folder above it.
    std::string steamAppId;
};

/// The guess the player confirms.
struct Guess {
    std::string title;
    std::optional<own::Kind> kind;
    /// The Steam app matched; empty when none was.
    std::string steamAppId;
    /// A `steam_appid.txt` says so, which a retyped title does not change.
    bool appIdOnDisk{false};
    /// Where the title came from, in words for the player.
    std::string from;
};

/// The ProductName, else FileDescription, in a Windows program's version resource; empty when it
/// has none or only an engine's placeholder (`BootstrapPackagedGame`, `UnrealGame`).
[[nodiscard]] std::string versionName(const std::filesystem::path& exe);

/// Whether `dir`'s name may say what a game is: not a drive, its root, a home or what holds homes.
/// Read as a path of either OS, whichever this one is.
[[nodiscard]] bool mayNameAGame(const std::filesystem::path& dir);

/// The file's own name as a title: separators as spaces, build suffixes (`_Steam`, `-Win64`,
/// `-Shipping`) dropped; empty for a generic launcher name (`start.sh`, `AppRun`, `game`).
[[nodiscard]] std::string fileTitle(const std::filesystem::path& file);

/// The program a file is, as it writes its name: the file's name up to its version and build words
/// ("Country-Box" of `Country-Box-linux-x86_64.AppImage`); empty for a generic launcher name.
[[nodiscard]] std::string programName(const std::filesystem::path& file);

/// What the files around `file` say, reading no folder above `stopAt`, the folder that holds the
/// game, when one is given.
[[nodiscard]] Clues cluesOf(const std::filesystem::path& file,
                            const std::filesystem::path& stopAt = {});

/// The app of `apps` called `title` word for word (`titleWords`), ignoring case and trademark
/// signs; a store's near matches, and a title whose punctuation splits other words, are not the
/// game.
[[nodiscard]] std::optional<StoreApp> sameTitle(const std::vector<StoreApp>& apps,
                                                std::string_view title);

/// What `file` is: each clue searched until one names a store app (the app of a `steam_appid.txt`
/// wins over a name), else the best clue. A shortcut's name, `shortcut`, is the first clue.
[[nodiscard]] Guess identify(const std::filesystem::path& file, const StoreSearch& search,
                             const std::string& shortcut = {});

/// The apps in Steam's `storesearch` answer.
[[nodiscard]] std::vector<StoreApp> parseStoreSearch(std::string_view json);

/// Steam's store search for `name`, its punctuation turned to spaces, which the search needs.
[[nodiscard]] std::string storeSearchUrl(std::string_view name,
                                         std::string_view store = steamStore);

} // namespace opensu::library::identify
