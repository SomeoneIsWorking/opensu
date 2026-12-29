// context_menu_controller — the menu a focused tile opens (iiSU: SELECT on a ROM, `pb0.java:2086`;
// right click on a tile) and what its entries do. The tile it is open for is kept, so an entry
// acts on it whatever the grid does meanwhile. Each entry closes the menu and does its one thing;
// Uninstall and Remove ask first through `confirm`, naming what goes. A sub-library (a store,
// another openSU, the player's own games, a console) offers Configure, and one the shell says
// is removable (an integration that is on, another openSU) Remove. A game can be added to the
// player's folders, taken out of the one open around it and gone to; a player's folder is renamed,
// given an icon, given a folder inside it, moved and deleted (`FolderController`).
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "folder_controller.hpp"
#include "library/shelf.hpp"
#include "preferences.hpp"
#include "ui/row_widgets.hpp"
#include "ui/screen_images.hpp"
#include "ui/setting_row.hpp"
#include "uninstall_prompt.hpp"
#include "update_request.hpp"

namespace opensu::app {

/// The ids of the menu's entries. A `menuLaunchId` followed by `:` and a game's id plays that
/// version of the tile's game.
inline constexpr std::string_view menuLaunchId = "menu.launch";
inline constexpr std::string_view menuInstallId = "menu.install";
inline constexpr std::string_view menuUpdateId = "menu.update";
inline constexpr std::string_view menuDetailsId = "menu.details";
inline constexpr std::string_view menuHideId = "menu.hide";
inline constexpr std::string_view menuUnhideId = "menu.unhide";
inline constexpr std::string_view menuAddHomeId = "menu.addHome";
inline constexpr std::string_view menuRemoveHomeId = "menu.removeHome";
inline constexpr std::string_view menuUninstallId = "menu.uninstall";
inline constexpr std::string_view menuOpenId = "menu.open";
inline constexpr std::string_view menuRefreshId = "menu.refresh";
inline constexpr std::string_view menuConfigureId = "menu.configure";
inline constexpr std::string_view menuRemoveId = "menu.remove";
inline constexpr std::string_view menuAddFolderId = "menu.addFolder";
inline constexpr std::string_view menuTakeOutId = "menu.takeOut";
inline constexpr std::string_view menuGoFolderId = "menu.goFolder";
inline constexpr std::string_view menuRenameFolderId = "menu.renameFolder";
inline constexpr std::string_view menuFolderIconId = "menu.folderIcon";
inline constexpr std::string_view menuFolderFilterId = "menu.folderFilter";
inline constexpr std::string_view menuNewInsideId = "menu.newFolderInside";
inline constexpr std::string_view menuMoveFolderId = "menu.moveFolder";
inline constexpr std::string_view menuDeleteFolderId = "menu.deleteFolder";
inline constexpr std::string_view menuFavouriteId = "menu.favourite";
inline constexpr std::string_view menuUnfavouriteId = "menu.unfavourite";
inline constexpr std::string_view menuPinTabId = "menu.pinTab";
inline constexpr std::string_view menuUnpinTabId = "menu.unpinTab";

/// Where a game's tile sits among the player's folders.
struct FolderPlace {
    /// The player's folder open around it, and its name; empty when none is.
    std::string openId{};
    std::string openName{};
    /// Whether the game is in any folder, and in Favourites.
    bool filed{false};
    bool favourite{false};
};

/// What the menu offers for `item`, first entry first. `hidden` is whether a game is hidden now;
/// `onHome` whether the tile is on Home, nothing for one that cannot be put there; `removable`
/// whether a store's or openSU's tile can be taken out of the library; `place` where a game
/// sits among the player's folders; `copies` the versions of a game, the tile's first.
[[nodiscard]] std::vector<ui::SettingsRow>
contextEntriesFor(const library::ShelfItem& item, bool hidden, std::optional<bool> onHome,
                  bool removable = false, const FolderPlace& place = {},
                  const std::vector<library::Game>& copies = {});

class ContextMenuController final : public ui::RowActions {
  public:
    /// What the entries do, in the shell app's terms.
    struct Hooks {
        /// The tile the grid has focused, or null when none.
        std::function<const library::ShelfItem*()> focused;
        /// Launches the focused game, or offers to install it.
        std::function<void()> launch;
        std::function<void()> details;
        /// Hides or shows `game`.
        std::function<void(const library::Game& game, bool hidden)> setHidden;
        /// Whether the tile is on Home; nothing for one that cannot be put there.
        std::function<std::optional<bool>(const library::ShelfItem& item)> onHome;
        /// Puts the tile on Home or takes it off.
        std::function<void(const library::ShelfItem& item, bool on)> setOnHome;
        std::function<void(const library::Folder& folder)> open;
        std::function<void()> refresh;
        /// Opens where `folder` is set up: its integration, LAN, the game folders, its console.
        std::function<void(const library::Folder& folder)> configure;
        /// Whether `launcher` can be taken out of the library: an integration that is on, or
        /// another openSU.
        std::function<bool(const library::Launcher& launcher)> removable;
        /// Takes `launcher` out of the library: its store's integration off, or another openSU
        /// forgotten.
        std::function<void(const library::Launcher& launcher)> remove;
        /// Where `game` sits among the player's folders.
        std::function<FolderPlace(const library::Game& game)> place;
        /// The versions of `game`, the one its tile plays first.
        std::function<std::vector<library::Game>(const library::Game& game)> copies;
        /// Plays the version `game`.
        std::function<void(const library::Game& game)> play;
    };

    /// What the entries act on.
    struct Services {
        const Preferences& preferences;
        UninstallPrompt& uninstall;
        UpdateRequest& update;
        FolderController& folders;
    };

    /// The menu goes on `navigator`'s stack, its icons from `images`.
    ContextMenuController(gpu2d::ui::Navigator& navigator, ui::ScreenImages& images,
                          audio::SdlSoundPlayer& sounds, Services services, Hooks hooks)
        : navigator_{navigator}, images_{images}, sounds_{sounds},
          preferences_{services.preferences}, uninstall_{services.uninstall},
          update_{services.update}, folders_{services.folders}, hooks_{std::move(hooks)} {
    }

    /// Opens the menu for the focused tile; nothing when no tile has focus.
    void open();
    /// Closes the menu with iiSU's Close sound.
    void close();
    [[nodiscard]] bool isOpen() const;

    // What the screen asks.
    /// The tile's name, which heads the menu.
    [[nodiscard]] const std::string& title() const noexcept {
        return title_;
    }
    /// Whether the menu is a game's, and the art that heads it: the wide one, else the cover;
    /// empty for a game without any.
    [[nodiscard]] bool onGame() const noexcept;
    [[nodiscard]] std::filesystem::path picture() const;
    [[nodiscard]] const std::vector<ui::SettingsRow>& entries() const noexcept {
        return entries_;
    }
    [[nodiscard]] ui::ScreenImages& images() const noexcept {
        return images_;
    }
    /// Closes the menu and does what entry `id` says to the tile it was opened for.
    void run(const std::string& id, int step) override;

  private:
    /// The menu on the stack, or null.
    [[nodiscard]] const gpu2d::ui::Screen* menu() const;
    /// Asks before uninstalling `game`, naming what goes, or says why it cannot be.
    void uninstall(const library::Game& game);
    /// Asks before taking `launcher` out of the library.
    void remove(const library::Launcher& launcher);
    /// Entry `id` on the player's folder `folder`.
    void runOnFolder(const std::string& id, const std::string& folder);

    gpu2d::ui::Navigator& navigator_;
    ui::ScreenImages& images_;
    audio::SdlSoundPlayer& sounds_;
    const Preferences& preferences_;
    UninstallPrompt& uninstall_;
    UpdateRequest& update_;
    FolderController& folders_;
    Hooks hooks_;
    /// Where the game the menu is open for sits among the folders.
    FolderPlace place_;
    /// The versions of that game.
    std::vector<library::Game> copies_;
    /// The tile the menu is open for.
    std::optional<library::ShelfItem> target_;
    std::string title_;
    std::vector<ui::SettingsRow> entries_;
};

} // namespace opensu::app
