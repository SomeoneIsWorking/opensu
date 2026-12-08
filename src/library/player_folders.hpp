// player_folders — the folders the player makes: a name, an icon, a parent folder and the games put
// in it. A game can be in several folders, so a folder is a tag shown as a folder. Games are kept
// under the key `HomeChoices` keeps them under (`shelf`'s `choiceSlot`), so every copy of a title
// is one game.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace paintedwall::library {

/// The icon a new folder gets.
inline constexpr std::string_view defaultFolderIcon = "folder";

struct PlayerFolder {
    /// Made when the folder is, never reused ("f1").
    std::string id{};
    std::string name{};
    /// One of the drawn folder icons, by name ("folder", "star").
    std::string icon{defaultFolderIcon};
    /// The folder it sits in; empty at the top.
    std::string parent{};
    /// The games put in it, in the order they were.
    std::vector<std::string> games{};

    bool operator==(const PlayerFolder&) const = default;
};

/// Every folder, and the one place they change.
class PlayerFolders {
  public:
    PlayerFolders() = default;
    /// The folders as saved; one whose parent is gone, or that would sit inside itself, moves to
    /// the top.
    explicit PlayerFolders(std::vector<PlayerFolder> folders);

    [[nodiscard]] const std::vector<PlayerFolder>& all() const noexcept {
        return folders_;
    }
    [[nodiscard]] const PlayerFolder* find(std::string_view id) const;

    /// Makes a folder named `name` inside `parent` (empty for the top) and gives its id; nothing
    /// when `parent` is no folder or `name` is blank.
    std::optional<std::string> create(std::string_view name, std::string_view parent = {});
    /// Whether the folder was there and `name` is not blank.
    bool rename(std::string_view id, std::string_view name);
    bool setIcon(std::string_view id, std::string_view icon);
    /// Moves the folder into `parent` (empty for the top); refused into itself or one of its own
    /// subfolders.
    bool setParent(std::string_view id, std::string_view parent);
    /// Deletes the folder alone: its subfolders move up to its parent, its games stay in the
    /// library.
    bool remove(std::string_view id);

    /// Puts the game kept under `game` in the folder; false when it was there or no such folder.
    bool add(std::string_view id, std::string_view game);
    /// Takes it out; false when it was not in it.
    bool take(std::string_view id, std::string_view game);
    [[nodiscard]] bool holds(std::string_view id, std::string_view game) const;

    /// The folders `game` is in, in the folders' order.
    [[nodiscard]] std::vector<const PlayerFolder*> foldersOf(std::string_view game) const;
    /// The folders directly inside `parent` (empty for the top), in the order they were made.
    [[nodiscard]] std::vector<const PlayerFolder*> children(std::string_view parent) const;
    /// The folder's names from the top down to it, joined by " / ".
    [[nodiscard]] std::string path(std::string_view id) const;
    /// The folder and the folders above it, the folder first.
    [[nodiscard]] std::vector<std::string> lineage(std::string_view id) const;

    bool operator==(const PlayerFolders&) const = default;

  private:
    PlayerFolder* edit(std::string_view id);
    /// Whether `id` is `ancestor` or sits somewhere inside it.
    [[nodiscard]] bool within(std::string_view id, std::string_view ancestor) const;

    std::vector<PlayerFolder> folders_;
};

} // namespace paintedwall::library
