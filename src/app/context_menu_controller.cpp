#include "context_menu_controller.hpp"

#include <algorithm>
#include <iterator>
#include <memory>
#include <utility>
#include <variant>

#include "context_menu_screen.hpp"
#include "gpu2d/ui/screen.hpp"
#include "library/game_builds.hpp"
#include "ui/game_details.hpp"
#include "ui/runner_mark.hpp"
#include "ui/version_names.hpp"

namespace opensu::app {
namespace {

ui::SettingsRow entry(std::string_view id, std::string label, ui::Icon icon) {
    return ui::withIcon(ui::makeRow(std::string{id}, ui::RowKind::Action, std::move(label), {}, {}),
                        icon);
}

} // namespace

std::vector<ui::SettingsRow> contextEntriesFor(const library::ShelfItem& item, bool hidden,
                                               std::optional<bool> onHome, bool removable,
                                               const FolderPlace& place,
                                               const std::vector<library::Game>& copies) {
    std::vector<ui::SettingsRow> entries;
    const auto homeEntry = [onHome] {
        return *onHome ? entry(menuRemoveHomeId, "Remove from Home", ui::Icon::House)
                       : entry(menuAddHomeId, "Add to Home", ui::Icon::House);
    };
    if (const auto* game = std::get_if<library::Game>(&item)) {
        ui::SettingsRow play = game->installed
                                   ? entry(menuLaunchId, "Launch", ui::Icon::QuickPlay)
                                   : entry(menuInstallId, "Install", ui::Icon::Downloads);
        play.streams = library::playsStreamed(*game);
        play.runner = ui::runnerMark(*game);
        const std::vector<std::string> names = ui::versionNames(copies);
        std::vector<ui::SettingsRow> others;
        for (std::size_t at = 1; at < copies.size(); ++at) {
            const library::Game& copy = copies[at];
            if (ui::playsNow(copy)) {
                ui::SettingsRow other =
                    entry(std::string{menuLaunchId} + ":" + library::buildKey(copy),
                          ui::versionPlayLabel(copy, names[at]), ui::Icon::QuickPlay);
                other.streams = library::playsStreamed(copy);
                other.runner = ui::runnerMark(copy);
                others.push_back(std::move(other));
            }
        }
        if (!others.empty() && game->installed) {
            play.label = ui::versionPlayLabel(copies.front(), names.front());
        }
        entries.push_back(std::move(play));
        std::ranges::move(others, std::back_inserter(entries));
        if (game->installed && game->updateAvailable && game->source != library::Source::Rom) {
            entries.push_back(entry(menuUpdateId, "Update", ui::Icon::Downloads));
        }
        entries.push_back(entry(menuDetailsId, "Details", ui::Icon::Info));
        entries.push_back(
            place.favourite
                ? entry(menuUnfavouriteId, "Remove from Favourites", ui::Icon::QuickStar)
                : entry(menuFavouriteId, "Add to Favourites", ui::Icon::QuickStar));
        entries.push_back(entry(menuAddFolderId, "Add to folder…", ui::Icon::FolderFolder));
        if (!place.openId.empty() && place.openId != library::favouritesId) {
            entries.push_back(
                entry(menuTakeOutId, "Remove from " + place.openName, ui::Icon::Close));
        }
        if (place.filed) {
            entries.push_back(entry(menuGoFolderId, "Go to folder…", ui::Icon::FolderFolder));
        }
        if (onHome) {
            entries.push_back(homeEntry());
        }
        entries.push_back(hidden ? entry(menuUnhideId, "Unhide game", ui::Icon::Eye)
                                 : entry(menuHideId, "Hide game", ui::Icon::Eye));
        if (game->installed && game->source != library::Source::Rom) {
            entries.push_back(entry(menuUninstallId, "Uninstall", ui::Icon::Trash));
        }
        return entries;
    }
    if (const auto* tile = std::get_if<library::FolderTile>(&item)) {
        entries.push_back(entry(menuOpenId, "Open", ui::Icon::FolderFolder));
        entries.push_back(tile->tab ? entry(menuUnpinTabId, "Remove the tab", ui::Icon::Bookmark)
                                    : entry(menuPinTabId, "Show as a tab", ui::Icon::Bookmark));
        if (!tile->builtIn) {
            entries.push_back(entry(menuRenameFolderId, "Rename", ui::Icon::Pencil));
        }
        entries.push_back(entry(menuFolderIconId, "Change icon", ui::Icon::Picture));
        if (tile->filled && !tile->builtIn) {
            entries.push_back(
                entry(menuFolderFilterId, "Change what fills it", ui::Icon::QuickSliders));
        }
        entries.push_back(entry(menuNewInsideId, "New folder inside", ui::Icon::QuickPlus));
        if (!tile->builtIn) {
            entries.push_back(entry(menuMoveFolderId, "Move to…", ui::Icon::Exit));
        }
        if (onHome) {
            entries.push_back(homeEntry());
        }
        if (!tile->builtIn) {
            entries.push_back(entry(menuDeleteFolderId, "Delete folder", ui::Icon::Trash));
        }
        return entries;
    }
    const auto* launcher = std::get_if<library::Launcher>(&item);
    // Another openSU's store or console is that openSU's to set up: nothing here configures or
    // removes it.
    const bool there = library::withinHost(item);
    const bool folder = library::folderOf(item).has_value() && !there;
    entries.push_back(entry(menuOpenId, "Open", ui::Icon::FolderFolder));
    if (folder) {
        entries.push_back(entry(menuConfigureId, "Configure", ui::Icon::Gear));
    }
    if (onHome) {
        entries.push_back(homeEntry());
    }
    entries.push_back(entry(menuRefreshId, "Refresh library", ui::Icon::Sync));
    if (launcher != nullptr && removable && !there) {
        entries.push_back(entry(menuRemoveId, "Remove", ui::Icon::Trash));
    }
    return entries;
}

const gpu2d::ui::Screen* ContextMenuController::menu() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const ContextMenuScreen*>(screen) != nullptr;
    });
    return found == open.end() ? nullptr : *found;
}

bool ContextMenuController::isOpen() const {
    return menu() != nullptr;
}

void ContextMenuController::open() {
    const library::ShelfItem* focused = hooks_.focused();
    if (focused == nullptr || isOpen()) {
        return;
    }
    target_ = *focused;
    bool hidden = false;
    title_.clear();
    place_ = {};
    copies_.clear();
    if (const auto* game = std::get_if<library::Game>(&*target_)) {
        title_ = game->title;
        hidden = preferences_.values().hidden.contains(*game);
        place_ = hooks_.place(*game);
        copies_ = hooks_.copies(*game);
    } else if (const std::optional<library::Folder> folder = library::folderOf(*target_)) {
        title_ = library::name(*folder);
    }
    const auto* launcher = std::get_if<library::Launcher>(&*target_);
    entries_ =
        contextEntriesFor(*target_, hidden, hooks_.onHome(*target_),
                          launcher != nullptr && hooks_.removable(*launcher), place_, copies_);
    // input-sound.md 3.4 OpenContextMenu: the home context menu becomes visible.
    sounds_.play(audio::Effect::OpenContextMenu);
    navigator_.push(std::make_unique<ContextMenuScreen>(*this));
}

bool ContextMenuController::onGame() const noexcept {
    return target_ && std::holds_alternative<library::Game>(*target_);
}

std::filesystem::path ContextMenuController::picture() const {
    const auto* game = target_ ? std::get_if<library::Game>(&*target_) : nullptr;
    if (game == nullptr) {
        return {};
    }
    return game->artworkWide.empty() ? game->artwork : game->artworkWide;
}

void ContextMenuController::close() {
    const gpu2d::ui::Screen* open = menu();
    if (open == nullptr) {
        return;
    }
    sounds_.play(audio::Effect::Close);
    navigator_.closeFrom(*open);
}

void ContextMenuController::run(const std::string& id, int /*step*/) {
    const gpu2d::ui::Screen* open = menu();
    if (open == nullptr || !target_) {
        return;
    }
    navigator_.closeFrom(*open);
    const library::ShelfItem target = *target_;
    const auto* game = std::get_if<library::Game>(&target);
    if (id == menuLaunchId || id == menuInstallId) {
        hooks_.launch();
    } else if (id == menuDetailsId) {
        hooks_.details();
    } else if (id == menuRefreshId) {
        hooks_.refresh();
    } else if (id == menuAddHomeId || id == menuRemoveHomeId) {
        hooks_.setOnHome(target, id == menuAddHomeId);
    } else if (id == menuOpenId) {
        if (const std::optional<library::Folder> folder = library::folderOf(target)) {
            hooks_.open(*folder);
        }
    } else if (id == menuConfigureId) {
        if (const std::optional<library::Folder> folder = library::folderOf(target)) {
            hooks_.configure(*folder);
        }
    } else if (id == menuRemoveId) {
        if (const auto* launcher = std::get_if<library::Launcher>(&target)) {
            remove(*launcher);
        }
    } else if (const auto* folder = std::get_if<library::FolderTile>(&target)) {
        runOnFolder(id, folder->id);
    } else if (game == nullptr) {
        return;
    } else if (id.starts_with(std::string{menuLaunchId} + ":")) {
        const std::string key = id.substr(menuLaunchId.size() + 1);
        const auto copy = std::ranges::find(copies_, key, library::buildKey);
        if (copy != copies_.end()) {
            hooks_.play(*copy);
        }
    } else if (id == menuUpdateId) {
        update_.request(*game);
    } else if (id == menuHideId || id == menuUnhideId) {
        hooks_.setHidden(*game, id == menuHideId);
    } else if (id == menuUninstallId) {
        uninstall(*game);
    } else if (id == menuAddFolderId) {
        folders_.addToFolder(*game);
    } else if (id == menuTakeOutId) {
        folders_.takeOut(place_.openId, *game);
    } else if (id == menuGoFolderId) {
        folders_.goToFolder(*game);
    } else if (id == menuFavouriteId || id == menuUnfavouriteId) {
        folders_.favourite(*game, id == menuFavouriteId);
    }
}

void ContextMenuController::runOnFolder(const std::string& id, const std::string& folder) {
    if (id == menuRenameFolderId) {
        folders_.rename(folder);
    } else if (id == menuFolderIconId) {
        folders_.changeIcon(folder);
    } else if (id == menuFolderFilterId) {
        folders_.changeFilter(folder);
    } else if (id == menuNewInsideId) {
        folders_.newFolder(folder);
    } else if (id == menuMoveFolderId) {
        folders_.move(folder);
    } else if (id == menuDeleteFolderId) {
        folders_.remove(folder);
    } else if (id == menuPinTabId || id == menuUnpinTabId) {
        folders_.showAsTab(folder, id == menuPinTabId);
    }
}

void ContextMenuController::remove(const library::Launcher& launcher) {
    const std::string name = library::name(library::Folder{launcher});
    const std::string what =
        launcher.source == library::Source::Remote
            ? "This device forgets " + name + " and its games. Pair again to see them."
            : name + "'s games leave the library. Add it again from Library's "
                     "Add tile.";
    navigator_.push(
        gpu2d::ui::confirm("Remove " + name + "?", what, "Remove", [this, launcher = launcher] {
            hooks_.remove(launcher);
        }));
}

void ContextMenuController::uninstall(const library::Game& game) {
    const std::optional<std::string> what = uninstall_.removal(game);
    if (!what) {
        return;
    }
    navigator_.push(gpu2d::ui::confirm(UninstallPrompt::question(game), *what, "Uninstall",
                                       [this, game = game] {
                                           uninstall_.start(game);
                                       }));
}

} // namespace opensu::app
