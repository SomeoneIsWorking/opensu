// player_folders — the player's folders: a name, an icon, a parent folder and the games in it. A
// game can be in several folders, so a folder is a tag shown as a folder. A folder holds the games
// put in it by hand and, when it has a rule, the games the rule holds less those taken out of it;
// Favourites is one, built in, whose rule is Steam's favourites. Any folder can be a tab beside
// Home and Library. Games are kept under the key `HomeChoices` keeps them under, so every copy of
// a title is one game.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::library {

/// The icon a new folder gets.
inline constexpr std::string_view defaultFolderIcon = "folder";
/// The built-in Favourites folder: its id, name, icon and rule.
inline constexpr std::string_view favouritesId = "favourites";
inline constexpr std::string_view favouritesName = "Favourites";
inline constexpr std::string_view favouritesIcon = "star";
/// The rule that holds the games a store marks favourite (`Game::favourite`).
inline constexpr std::string_view favouriteRule = "favourite";
/// The rule that holds the games installed on this device, none that another openSU streams.
inline constexpr std::string_view installedRule = "installed";
/// The rule that holds the games carrying store tag `tag` (`Game::tags`).
[[nodiscard]] inline std::string tagRule(std::uint32_t tag) {
    return "tag:" + std::to_string(tag);
}

/// A game as the folders see it: the key it is kept under and the rules that hold it.
struct GameSlot {
    std::string key{};
    std::vector<std::string> rules{};
};

struct PlayerFolder {
    /// Made when the folder is, never reused ("f1"); `favouritesId` for Favourites.
    std::string id{};
    std::string name{};
    /// One of the drawn folder icons, by name ("folder", "star").
    std::string icon{defaultFolderIcon};
    /// The folder it sits in; empty at the top.
    std::string parent{};
    /// What fills it besides the player's hand; empty for none.
    std::string rule{};
    /// The games put in it by hand, in the order they were.
    std::vector<std::string> games{};
    /// The games its rule holds that the player took out.
    std::vector<std::string> removed{};

    bool operator==(const PlayerFolder&) const = default;
};

/// Every folder, the tabs among them, and the one place they change.
class PlayerFolders {
  public:
    /// Favourites alone, as a tab.
    PlayerFolders();
    /// The folders and tabs as saved, Favourites added when missing; nothing for `tabs` is
    /// Favourites as a tab. A folder whose parent is gone, or that would sit inside itself, moves
    /// to the top; a tab that is no folder goes.
    PlayerFolders(std::vector<PlayerFolder> folders, std::optional<std::vector<std::string>> tabs);

    [[nodiscard]] const std::vector<PlayerFolder>& all() const noexcept {
        return folders_;
    }
    [[nodiscard]] const PlayerFolder* find(std::string_view id) const;
    /// Whether it is built in: never renamed, moved or deleted.
    [[nodiscard]] static bool builtIn(std::string_view id) noexcept {
        return id == favouritesId;
    }

    /// Makes a folder named `name` inside `parent` (empty for the top), filled by `rule` as well as
    /// by hand, and gives its id; nothing when `parent` is no folder or `name` is blank.
    std::optional<std::string> create(std::string_view name, std::string_view parent = {},
                                      std::string_view rule = {});
    /// The first folder filled by `rule`; null when none is.
    [[nodiscard]] const PlayerFolder* withRule(std::string_view rule) const;
    /// Whether the folder was there, is not built in and `name` is not blank.
    bool rename(std::string_view id, std::string_view name);
    bool setIcon(std::string_view id, std::string_view icon);
    /// Moves the folder into `parent` (empty for the top); refused into itself or one of its own
    /// subfolders, and for a built-in folder.
    bool setParent(std::string_view id, std::string_view parent);
    /// Deletes the folder alone: its subfolders move up to its parent, its games stay in the
    /// library, its tab goes. Refused for a built-in folder.
    bool remove(std::string_view id);

    /// Puts `game` in the folder; false when it was in it or no such folder.
    bool add(std::string_view id, const GameSlot& game);
    /// Takes it out; false when it was not in it.
    bool take(std::string_view id, const GameSlot& game);
    /// Whether the folder holds `game`: put in by hand, or held by its rule and not taken out.
    [[nodiscard]] bool holds(std::string_view id, const GameSlot& game) const;

    /// The folders `game` is in, in the folders' order.
    [[nodiscard]] std::vector<const PlayerFolder*> foldersOf(const GameSlot& game) const;
    /// The folders directly inside `parent` (empty for the top), in the order they were made.
    [[nodiscard]] std::vector<const PlayerFolder*> children(std::string_view parent) const;
    /// The folder's names from the top down to it, joined by " / ".
    [[nodiscard]] std::string path(std::string_view id) const;
    /// The folder and the folders above it, the folder first.
    [[nodiscard]] std::vector<std::string> lineage(std::string_view id) const;

    /// The folders shown as tabs after Home and Library, in the order they were made tabs.
    [[nodiscard]] const std::vector<std::string>& tabs() const noexcept {
        return tabs_;
    }
    [[nodiscard]] bool isTab(std::string_view id) const;
    /// Makes the folder a tab, last; false when it is one or no such folder.
    bool pin(std::string_view id);
    /// Stops it being a tab; false when it was not one.
    bool unpin(std::string_view id);

    bool operator==(const PlayerFolders&) const = default;

  private:
    PlayerFolder* edit(std::string_view id);
    /// Whether `id` is `ancestor` or sits somewhere inside it.
    [[nodiscard]] bool within(std::string_view id, std::string_view ancestor) const;

    std::vector<PlayerFolder> folders_;
    std::vector<std::string> tabs_;
};

} // namespace opensu::library
