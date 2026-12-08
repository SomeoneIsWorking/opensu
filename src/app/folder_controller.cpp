#include "folder_controller.hpp"

#include <algorithm>
#include <cctype>
#include <memory>

#include "gpu2d/ui/screen.hpp"
#include "row_page_screen.hpp"
#include "ui/entry_screen.hpp"
#include "ui/icon_catalogue.hpp"

namespace paintedwall::app {
namespace {

constexpr std::string_view pickPrefix = "folder-pick:";
constexpr std::string_view newId = "folder-new";
constexpr std::string_view goPrefix = "folder-go:";
constexpr std::string_view iconPrefix = "folder-icon:";
constexpr std::string_view movePrefix = "folder-move:";
constexpr std::string_view nameCardId = "folder-name";
/// The longest folder name, in bytes.
constexpr std::size_t longestName = 64;

std::string trimmed(std::string_view text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) {
        return {};
    }
    return std::string{text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1)};
}

/// Every folder, each by its path, in the order made.
std::vector<std::pair<std::string, std::string>> byPath(const library::PlayerFolders& folders) {
    std::vector<std::pair<std::string, std::string>> out;
    for (const library::PlayerFolder& folder : folders.all()) {
        out.emplace_back(folder.id, folders.path(folder.id));
    }
    std::ranges::stable_sort(out, {}, &std::pair<std::string, std::string>::second);
    return out;
}

} // namespace

void FolderController::commit() {
    preferences_.save();
    hooks_.changed();
}

void FolderController::pushPage(std::string id,
                                ui::SettingsCategory (FolderController::*page)() const,
                                bool icons) {
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<RowPageScreen>(
        std::move(id),
        [this, page] {
            return (this->*page)();
        },
        *this, chrome_, RowPageScreen::Left{}, icons ? &images_ : nullptr));
}

void FolderController::addToFolder(const library::Game& game) {
    game_ = game;
    slot_ = hooks_.slotOf(game);
    pushPage("folder-add", &FolderController::addPage);
}

ui::SettingsCategory FolderController::addPage() const {
    ui::SettingsCategory page{"folder-add", game_ ? "Add " + game_->title + " to folders" : "", {}};
    for (const auto& [id, path] : byPath(folders())) {
        page.rows.push_back(
            ui::makeToggle(std::string{pickPrefix} + id, path, {}, folders().holds(id, slot_)));
    }
    page.rows.push_back(ui::makeRow(std::string{newId}, ui::RowKind::Action, "New folder…",
                                    "Made with this game in it", {}));
    return page;
}

void FolderController::goToFolder(const library::Game& game) {
    game_ = game;
    slot_ = hooks_.slotOf(game);
    const std::vector<const library::PlayerFolder*> in = folders().foldersOf(slot_);
    if (in.empty()) {
        hooks_.say(game.title + " is in no folder", true);
        return;
    }
    if (in.size() == 1) {
        hooks_.show(in.front()->id, game.id);
        return;
    }
    pushPage("folder-go", &FolderController::goPage);
}

ui::SettingsCategory FolderController::goPage() const {
    ui::SettingsCategory page{"folder-go", game_ ? "Folders with " + game_->title : "", {}};
    for (const auto& [id, path] : byPath(folders())) {
        if (folders().holds(id, slot_)) {
            page.rows.push_back(
                ui::makeRow(std::string{goPrefix} + id, ui::RowKind::Action, path, {}, {}));
        }
    }
    return page;
}

void FolderController::takeOut(const std::string& id, const library::Game& game) {
    const library::PlayerFolder* folder = folders().find(id);
    if (folder == nullptr) {
        return;
    }
    const std::string name = folder->name;
    if (folders().take(id, hooks_.slotOf(game))) {
        commit();
        hooks_.say(game.title + " taken out of " + name, false);
    }
}

void FolderController::favourite(const library::Game& game, bool on) {
    const library::GameSlot slot = hooks_.slotOf(game);
    const std::string id{library::favouritesId};
    if (on ? folders().add(id, slot) : folders().take(id, slot)) {
        commit();
        hooks_.say(game.title + (on ? " added to " : " taken out of ") +
                       std::string{library::favouritesName},
                   false);
    }
}

void FolderController::showAsTab(const std::string& id, bool on) {
    const library::PlayerFolder* folder = folders().find(id);
    if (folder == nullptr) {
        return;
    }
    const std::string name = folder->name;
    if (on ? folders().pin(id) : folders().unpin(id)) {
        commit();
        hooks_.say(name + (on ? " is a tab" : " is no longer a tab"), false);
    }
}

void FolderController::newFolder(const std::string& parent) {
    game_.reset();
    askName("New folder", {}, [this, parent](const std::string& name) {
        if (const std::optional<std::string> made = folders().create(name, parent)) {
            commit();
            hooks_.say(name + " made", false);
        }
    });
}

void FolderController::rename(const std::string& id) {
    const library::PlayerFolder* folder = folders().find(id);
    if (folder == nullptr) {
        return;
    }
    askName("Rename " + folder->name, folder->name, [this, id](const std::string& name) {
        if (folders().rename(id, name)) {
            commit();
        }
    });
}

void FolderController::changeIcon(const std::string& id) {
    if (folders().find(id) == nullptr) {
        return;
    }
    folder_ = id;
    pushPage("folder-icon", &FolderController::iconPage, true);
}

ui::SettingsCategory FolderController::iconPage() const {
    const library::PlayerFolder* folder = folders().find(folder_);
    ui::SettingsCategory page{"folder-icon", folder ? folder->name + "'s icon" : "", {}};
    for (const ui::FolderIcon& each : ui::folderIcons) {
        const bool chosen = folder != nullptr && folder->icon == each.name;
        std::string label{each.name};
        label.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(label.front())));
        ui::SettingsRow row =
            ui::makeRow(std::string{iconPrefix} + std::string{each.name}, ui::RowKind::Action,
                        std::move(label), {}, chosen ? "Chosen" : "");
        row.icon = each.icon;
        page.rows.push_back(std::move(row));
    }
    return page;
}

void FolderController::move(const std::string& id) {
    if (folders().find(id) == nullptr) {
        return;
    }
    folder_ = id;
    pushPage("folder-move", &FolderController::movePage);
}

ui::SettingsCategory FolderController::movePage() const {
    const library::PlayerFolder* folder = folders().find(folder_);
    ui::SettingsCategory page{"folder-move", folder ? "Move " + folder->name : "", {}};
    if (folder == nullptr) {
        return page;
    }
    page.rows.push_back(ui::makeRow(std::string{movePrefix}, ui::RowKind::Action, "Library",
                                    "The top, beside the stores",
                                    folder->parent.empty() ? "Here now" : ""));
    for (const auto& [id, path] : byPath(folders())) {
        const std::vector<std::string> above = folders().lineage(id);
        if (std::ranges::find(above, folder_) != above.end()) {
            continue;
        }
        page.rows.push_back(ui::makeRow(std::string{movePrefix} + id, ui::RowKind::Action, path, {},
                                        folder->parent == id ? "Here now" : ""));
    }
    return page;
}

void FolderController::remove(const std::string& id) {
    const library::PlayerFolder* folder = folders().find(id);
    if (folder == nullptr) {
        return;
    }
    const std::string name = folder->name;
    const bool nested = !folders().children(id).empty();
    navigator_.push(
        gpu2d::ui::confirm("Delete " + name + "?",
                           std::string{"Its games stay in your library."} +
                               (nested ? " The folders inside it move up a level." : ""),
                           "Delete", [this, id, name] {
                               if (folders().remove(id)) {
                                   commit();
                                   hooks_.say(name + " deleted", false);
                               }
                           }));
}

void FolderController::run(const std::string& id, int /*step*/) {
    const std::string_view pick{id};
    if (pick.starts_with(pickPrefix)) {
        const std::string folder{pick.substr(pickPrefix.size())};
        if (!folders().add(folder, slot_)) {
            folders().take(folder, slot_);
        }
        commit();
    } else if (pick == newId) {
        askName("New folder", {}, [this](const std::string& name) {
            if (const std::optional<std::string> made = folders().create(name)) {
                folders().add(*made, slot_);
                commit();
            }
        });
    } else if (pick.starts_with(goPrefix)) {
        navigator_.pop();
        if (game_) {
            hooks_.show(std::string{pick.substr(goPrefix.size())}, game_->id);
        }
    } else if (pick.starts_with(iconPrefix)) {
        navigator_.pop();
        if (folders().setIcon(folder_, pick.substr(iconPrefix.size()))) {
            commit();
        }
    } else if (pick.starts_with(movePrefix)) {
        navigator_.pop();
        if (folders().setParent(folder_, pick.substr(movePrefix.size()))) {
            commit();
        }
    }
}

void FolderController::askName(std::string title, std::string start,
                               std::function<void(std::string)> done) {
    draft_ = std::move(start);
    named_ = std::move(done);
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<ui::EntryScreen>(
        ui::Entry{.id = std::string{nameCardId},
                  .title = std::move(title),
                  .note = "Folders hold games; a game can be in several.",
                  .label = "Name",
                  .placeholder = "Folder name",
                  .secret = false,
                  .mostBytes = longestName,
                  .text = [this]() -> const std::string& {
                      return draft_;
                  },
                  .changed =
                      [this](std::string text) {
                          draft_ = std::move(text);
                      },
                  .submitted =
                      [this] {
                          closeName();
                          const std::string name = trimmed(draft_);
                          if (name.empty()) {
                              hooks_.say("A folder needs a name", true);
                              return;
                          }
                          if (named_) {
                              named_(name);
                          }
                      },
                  .cancelled =
                      [this] {
                          closeName();
                      }}));
    keyboard_.open();
}

void FolderController::closeName() {
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id() == nameCardId) {
            sounds_.play(audio::Effect::Close);
            navigator_.closeFrom(*screen);
            return;
        }
    }
}

} // namespace paintedwall::app
