// shelf — what one screen of the grid holds. Home holds the store games and the player's own games
// installed here, less those the player took off it, and the games and consoles the player added
// (`HomeChoices`), or Library's add tiles while it would hold none. Library holds one tile per
// launcher (the player's own games two of them, this OS's programs and Windows ones run under
// Wine, and one per openSU on the LAN whose games are listed), the stores' giveaways, the add
// tiles, the combined library and one per console with ROMs. Opening one of the folders holds its
// games; Giveaways and the add tiles open screens of their own.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game.hpp"
#include "home_choices.hpp"
#include "player_folders.hpp"
#include "sections.hpp"

namespace opensu::library {

/// A system with ROMs here, standing for all of them in Library.
struct Console {
    /// ES-DE system name, the ROMs' `sourceId` ("gc").
    std::string system;
    /// The name the player reads ("GameCube").
    std::string label;
    std::size_t games{0};
    /// For one of another openSU's consoles: that openSU's peer id; its ROMs are those it lists
    /// as running on `label` (`RemoteVersion::platform`). Empty for a console here.
    std::string hostId{};

    bool operator==(const Console&) const = default;
};

/// A store present here, standing for every game owned in it, installed or not; or the player's
/// own games of one kind.
struct Launcher {
    Source source{Source::Steam};
    std::size_t games{0};
    /// Whether the store listed its games on the last read; false when it needs signing in.
    bool ready{true};
    /// Whether its first listing has not come back yet; not `ready`, but nothing to sign in to.
    bool loading{false};
    /// For `Source::Remote`, the openSU whose games it holds: its peer id and name.
    std::string hostId{};
    std::string hostName{};
    /// For `Source::Remote`, whether that openSU answers now.
    bool online{true};
    /// For `Source::Remote`, the title of the game playing there now; empty when none is.
    std::string playing{};
    /// For `Source::Own`, whether it holds the Windows games run under Wine (`own::nativeOwn`
    /// false) rather than this OS's own programs.
    bool wine{false};
    /// The name it shows when its source's does not fit: another openSU's own programs, named
    /// as that openSU's system ("Linux"). Empty for the source's name.
    std::string label{};

    bool operator==(const Launcher&) const = default;
};

/// The screens of the stores that Library has a tile for, beside the launchers.
enum class PlaceKind : std::uint8_t {
    /// The stores' free-to-keep offers.
    Giveaways,
    /// The player's Steam friends.
    Friends,
};

/// A tile that opens one of them.
struct Place {
    PlaceKind kind{};

    /// The tile's and the screen's name.
    [[nodiscard]] std::string_view name() const noexcept;
    /// What names it to the control channel and across a catalogue update.
    [[nodiscard]] std::string_view key() const noexcept;
    /// The tile's second line.
    [[nodiscard]] std::string_view caption() const noexcept;

    bool operator==(const Place&) const = default;
};

/// A tile that adds to the library: a game of the player's own, a ROM folder, an integration not
/// set up yet. The shell says which tiles there are and acts on a pressed one by its id.
struct AddTile {
    std::string id;
    std::string name;
    std::string caption;

    bool operator==(const AddTile&) const = default;
};

/// One of the player's folders (`PlayerFolders`), with what it holds now.
struct FolderTile {
    std::string id{};
    std::string name{};
    std::string icon{};
    /// The folders directly inside it, and its games in the library.
    std::size_t folders{0};
    std::size_t games{0};
    /// Whether it is a tab beside Home and Library, and whether it is built in (Favourites).
    bool tab{false};
    bool builtIn{false};

    bool operator==(const FolderTile&) const = default;
};

/// A tile that opens a shelf of its own.
using Folder = std::variant<Console, Launcher, FolderTile>;
using ShelfItem = std::variant<Game, Console, Launcher, Place, AddTile, FolderTile>;

/// The folder a shelf item opens, or nothing for a game.
[[nodiscard]] std::optional<Folder> folderOf(const ShelfItem& item);

/// The folder as the control channel names it: the system, "launcher:steam",
/// "launcher:own:native", "launcher:own:windows", "launcher:lan:<peer id>" or, for the player's,
/// "folder:<id>".
[[nodiscard]] std::string key(const Folder& folder);

/// The folder's name as the player reads it; the player's own games by their OS: this one's
/// (`ownSystemName`), or "Windows" for those under Wine.
[[nodiscard]] std::string name(const Folder& folder);

/// The launcher `game` of this machine is listed under, by source and, for one of the player's
/// own, its kind; another openSU's game's carries no host.
[[nodiscard]] Launcher launcherOf(const Game& game);

/// The game of `games` playing now on the openSU `hostId`, as it lists it; null when none is.
[[nodiscard]] const Game* playingOn(const std::vector<Game>& games, std::string_view hostId);

/// `game` as the folders see it: the key Home's choices keep it under (its first copy in `games`
/// that is no ROM, else its preferred copy, so a change of preferred copy keeps it), and the rules
/// any copy meets (a store's favourite, its store tags).
[[nodiscard]] GameSlot gameSlot(const std::vector<Game>& games, const Game& game);
/// A title as the folders see it, from its versions, preferred first (`TitleCopies::ordered`).
[[nodiscard]] GameSlot gameSlot(std::span<const Game* const> versions);

/// A store tag the library's games carry, for making an automatic folder of it.
struct TagCount {
    std::uint32_t tag{0};
    std::string name;
    /// The games carrying it, each counted once whatever its copies.
    std::size_t games{0};

    bool operator==(const TagCount&) const = default;
};

/// The tags of `names` that the games of `games` carry, the most carried first, then by name.
[[nodiscard]] std::vector<TagCount> tagCounts(const std::vector<Game>& games,
                                              const std::map<std::uint32_t, std::string>& names);

/// The tiles of the folders directly inside `parent` (empty for the top), each counting the games
/// of `games` it holds.
[[nodiscard]] std::vector<FolderTile>
folderTiles(const std::vector<Game>& games, const PlayerFolders& folders, std::string_view parent);

/// Every folder's tile, in the order made.
[[nodiscard]] std::vector<FolderTile> everyFolderTile(const std::vector<Game>& games,
                                                      const PlayerFolders& folders);

/// One console per system with ROMs, in the known systems' order.
[[nodiscard]] std::vector<Console> consoles(const std::vector<Game>& games);

/// Whether a store in `sources` is still loading its first listing.
[[nodiscard]] bool anyLoading(const std::vector<SourceStatus>& sources);

/// The ids of the games on Home, in its order, each its first version here, as another openSU
/// is told them.
[[nodiscard]] std::vector<std::string> homeGameIds(const std::vector<Game>& games,
                                                   const HomeChoices& choices);

/// Home: the player's folders the player put on it, at any depth, in the order made; the
/// sub-libraries on it, in Library's order (consoles unless the player took them off; stores and
/// other openSUs once the player added them), then the games in `games`' order
/// (the library's sort): each game once, as its preferred version (`gameTitles`), when that is a
/// store game or one of the player's own installed here, unless the player took it off, and each
/// game the player added whose preferred version is a ROM, not installed or on another openSU
/// . With none of those, the add tiles `adds` once no store in `sources` is still loading its
/// first listing; nothing while one is. Then each paired openSU's Home: its launcher, then
/// the games on its Home in its order, each as its game's tile, leaving out a game already shown.
[[nodiscard]] std::vector<ShelfItem> homeShelf(const std::vector<Game>& games,
                                               const std::vector<SourceStatus>& sources,
                                               const std::vector<AddTile>& adds,
                                               const HomeChoices& choices,
                                               const PlayerFolders& folders);

/// Whether `item` is on Home: a game as its title's preferred copy in `games`, a console or a
/// store's or another openSU's library; nothing for a tile that cannot be put on Home.
[[nodiscard]] std::optional<bool> onHome(const std::vector<Game>& games, const ShelfItem& item,
                                         const HomeChoices& choices);

/// Puts `item`, a game or a sub-library, on Home or takes it off.
void setOnHome(const std::vector<Game>& games, const ShelfItem& item, bool on,
               HomeChoices& choices);

/// Library: the player's top-level folders in the order made, then one launcher per store that is
/// not absent, Steam, Epic, GOG, then the player's own games of this OS and then their Windows
/// ones, each when there are any, then one per openSU on the LAN with games listed, by its
/// name; Giveaways when a store has a launcher, and Friends when one lists the player's friends
/// (`SourceStatus::friends`); then one console per system with ROMs, in the known
/// systems' order; then the add tiles `adds`, in their order. No game is a tile of its own here.
[[nodiscard]] std::vector<ShelfItem> libraryShelf(const std::vector<Game>& games,
                                                  const std::vector<SourceStatus>& sources,
                                                  const std::vector<AddTile>& adds,
                                                  const PlayerFolders& folders);

/// One console's ROMs, in catalog order: `console` here, or another openSU's (`Console::hostId`).
[[nodiscard]] std::vector<ShelfItem> consoleShelf(const std::vector<Game>& games,
                                                  const Console& console);

/// Whether `item` is one of another openSU's stores, own games or consoles, opened inside that
/// openSU's launcher: a folder of its games there, not of anything set up here.
[[nodiscard]] bool withinHost(const ShelfItem& item);

/// One launcher's whole library, installed or not, in catalog order: a store's, or one of another
/// openSU's stores, own games or consoles. Another openSU's own launcher holds those, laid out as
/// this Library is: its stores, its own games, then its consoles. A tile here stands for that
/// launcher's game, so `ownedIn` stays empty.
[[nodiscard]] std::vector<ShelfItem> launcherShelf(const std::vector<Game>& games,
                                                   const Launcher& launcher);

/// Every game once, as its preferred version, with every store it is owned in.
[[nodiscard]] std::vector<ShelfItem> everyGameShelf(const std::vector<Game>& games);

/// One of the player's folders: the folders inside it, then its games, each its title's preferred
/// copy, in `games`' order.
[[nodiscard]] std::vector<ShelfItem> playerFolderShelf(const std::vector<Game>& games,
                                                       const PlayerFolders& folders,
                                                       std::string_view id);

/// What a folder holds.
[[nodiscard]] std::vector<ShelfItem>
folderShelf(const std::vector<Game>& games, const PlayerFolders& folders, const Folder& folder);

/// `shelf` flat: every game on it and in its folders, at any depth, once as its title, in `games`'
/// order, then its tiles that open no folder. A game shows as its preferred copy among those found.
/// The games of an openSU that is offline show only where there are no others.
[[nodiscard]] std::vector<ShelfItem> flatShelf(const std::vector<Game>& games,
                                               const PlayerFolders& folders,
                                               std::vector<ShelfItem> shelf);

/// The pages the player shows flat, each by its tab's or its open folder's key.
class FlatPages {
  public:
    FlatPages() = default;
    explicit FlatPages(std::vector<std::string> keys);

    [[nodiscard]] bool contains(std::string_view page) const;
    /// Shows `page` flat, or with its folders when it was flat.
    void toggle(const std::string& page);
    /// The keys, sorted, as the settings file keeps them.
    [[nodiscard]] const std::vector<std::string>& keys() const noexcept {
        return keys_;
    }

    bool operator==(const FlatPages&) const = default;

  private:
    std::vector<std::string> keys_;
};

/// Which shelf the grid shows: a tab's, or a folder's inside it; the player's folders nest, so
/// folders open one inside another.
class ShelfBrowser {
  public:
    /// The shelf for the current place. A console or launcher that has emptied, or a player's
    /// folder that was deleted, returns to the shelf it was opened from, to the slot it was entered
    /// from (`takeReturn`); a player's folder that empties stays open. A page of `flat` shows as
    /// `flatShelf` makes it.
    [[nodiscard]] std::vector<ShelfItem>
    shelf(const std::vector<Game>& games, const std::vector<SourceStatus>& sources,
          const std::vector<AddTile>& adds, const HomeChoices& home, const PlayerFolders& folders,
          const FlatPages& flat = {});

    /// The page `shelf` last showed, as `FlatPages` keeps it: the innermost open folder's key, else
    /// the tab's.
    [[nodiscard]] std::string page() const;
    /// Whether that page has folders, shown or flattened: whether showing it flat changes it.
    [[nodiscard]] bool hasFolders() const noexcept {
        return hasFolders_;
    }

    /// The slot to focus in the section an emptied folder returned to, once; nothing when none
    /// did since the last call.
    [[nodiscard]] std::optional<std::size_t> takeReturn() noexcept {
        return std::exchange(returned_, std::nullopt);
    }

    /// Opens a folder inside the shelf showing, remembering which of its slots had focus.
    void open(const Folder& folder, std::size_t from);

    /// Whether a folder is open, which is when `back` does anything.
    [[nodiscard]] bool canBack() const noexcept {
        return !open_.empty();
    }

    /// Closes the innermost folder and gives the slot to focus in the shelf it was opened from, or
    /// nothing when no folder is open.
    [[nodiscard]] std::optional<std::size_t> back();

    /// Closes every folder, back to the section's shelf, and gives the slot to focus there, or
    /// nothing when no folder is open.
    [[nodiscard]] std::optional<std::size_t> top();

    /// Closes the folders above depth `depth` (0 is the section's shelf) and gives the slot to
    /// focus there, or nothing when that is where it is.
    [[nodiscard]] std::optional<std::size_t> backTo(std::size_t depth);

    /// Remembers `focus`, the grid's focus now, as where the active section is left.
    void leave(std::size_t focus);

    /// Moves `delta` tabs along the dock, closing any folder; the result is the slot to focus
    /// in the tab arrived at, where it was last left.
    [[nodiscard]] std::size_t cycle(int delta);

    /// What the active tab shows.
    [[nodiscard]] Section section() const noexcept {
        return sections_.active().section;
    }
    [[nodiscard]] const Tab& tab() const noexcept {
        return sections_.active();
    }
    /// The dock's tabs: Home, Library, then the folders shown as tabs as `shelf` last saw them.
    [[nodiscard]] const std::vector<Tab>& tabs() const noexcept {
        return sections_.tabs();
    }
    /// How many steps along the dock reach `to`; `cycle` takes it.
    [[nodiscard]] int stepsTo(const Tab& to) const noexcept {
        return sections_.stepsTo(to);
    }
    /// Whether a step of `by` from the active tab passes the tabs' end.
    [[nodiscard]] bool atTabsEnd(int by) const noexcept {
        return sections_.atEnd(by);
    }

    /// The innermost open folder, or nothing at a section's top.
    [[nodiscard]] std::optional<Folder> folder() const {
        return open_.empty() ? std::nullopt : std::optional{open_.back().folder};
    }

    /// The open folders, outermost first.
    [[nodiscard]] std::vector<Folder> path() const;

    /// The launcher whose library is open, or nothing.
    [[nodiscard]] std::optional<Source> launcher() const noexcept {
        const Launcher* open =
            open_.empty() ? nullptr : std::get_if<Launcher>(&open_.back().folder);
        return open == nullptr ? std::nullopt : std::optional{open->source};
    }

  private:
    /// The current place's own shelf, its folders as tiles.
    [[nodiscard]] std::vector<ShelfItem> foldedShelf(const std::vector<Game>& games,
                                                     const std::vector<SourceStatus>& sources,
                                                     const std::vector<AddTile>& adds,
                                                     const HomeChoices& home,
                                                     const PlayerFolders& folders);

    struct Opened {
        Folder folder;
        /// The focus it was entered from, in the shelf it was opened from.
        std::size_t from{0};
    };

    Sections sections_;
    std::vector<Opened> open_;
    /// Where an emptied folder returned to, until taken.
    std::optional<std::size_t> returned_;
    /// Where each tab was left, by its key.
    std::map<std::string, std::size_t> left_;
    bool hasFolders_{false};
};

} // namespace opensu::library
