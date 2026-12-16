#include "updates_controller.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string_view>

#include "updates_screen.hpp"

namespace opensu::app {
namespace {

using ui::RowKind;
using Step = update::SelfUpdate::Step;

constexpr std::string_view gamesTabId = "games";
constexpr std::string_view openSuTabId = "opensu";
constexpr std::string_view gamePrefix = "game.";
constexpr const char* updateRowId = "opensu.update";
constexpr const char* checkRowId = "opensu.check";

/// The Newest release row's value.
std::string newestLine(const update::SelfUpdate::Status& status) {
    switch (status.step) {
    case Step::Unchecked:
        return "Not checked yet";
    case Step::Checking:
        return "Checking";
    case Step::Current:
        return status.newest + ", the one running";
    case Step::Failed:
        return status.newest.empty() ? "Unknown" : status.newest;
    case Step::Available:
    case Step::Downloading:
    case Step::Confirming:
        break;
    }
    return status.newest;
}

/// The Update row's value.
std::string updateLine(const update::SelfUpdate::Status& status) {
    switch (status.step) {
    case Step::Downloading:
        return "Downloading " + std::to_string(std::lround(status.fraction * 100.0)) + "%";
    case Step::Confirming:
        return "Confirm on the system's screen";
    case Step::Failed:
        return "Try again";
    case Step::Unchecked:
    case Step::Checking:
    case Step::Current:
    case Step::Available:
        break;
    }
    return "Download and install " + status.newest;
}

} // namespace

void UpdatesController::open(const std::string& tab, const std::string& row) {
    if (!isOpen()) {
        // input-sound.md 3.4 Open: a panel appears.
        sounds_.play(audio::Effect::Open);
        chosen_ = std::string{gamesTabId};
        navigator_.push(std::make_unique<UpdatesScreen>(*this, chrome_));
    }
    if (self_ != nullptr && !self_->status().updatable) {
        self_->check();
    }
    refresh();
    if (!tab.empty()) {
        choose(tab);
    }
    if (!row.empty()) {
        static_cast<void>(tabs());
        static_cast<void>(navigator_.focus(row));
    }
}

void UpdatesController::close() {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const UpdatesScreen*>(screen) != nullptr;
    });
    if (found == open.end()) {
        return;
    }
    // input-sound.md 3.4 Close: the player dismisses a panel.
    sounds_.play(audio::Effect::Close);
    navigator_.closeFrom(**found);
}

bool UpdatesController::isOpen() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    return std::ranges::any_of(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const UpdatesScreen*>(screen) != nullptr;
    });
}

void UpdatesController::refresh() {
    stale_ = true;
}

std::string UpdatesController::tab() const {
    if (!isOpen() || !tabs_) {
        return {};
    }
    const auto found = std::ranges::find(*tabs_, chosen_, &ui::SettingsCategory::id);
    return found == tabs_->end() ? std::string{} : found->label;
}

void UpdatesController::service() {
    if (self_ == nullptr) {
        return;
    }
    const Step before = self_->status().step;
    if (!self_->service()) {
        return;
    }
    refresh();
    const update::SelfUpdate::Status now = self_->status();
    if (before == Step::Checking && now.step == Step::Available) {
        hooks_.say(OPENSU_DISPLAY_NAME " " + now.newest + " is out: Settings › About › Updates",
                   false);
    }
}

std::string UpdatesController::summary() const {
    if (self_ != nullptr) {
        const update::SelfUpdate::Status status = self_->status();
        if (status.updatable) {
            return OPENSU_DISPLAY_NAME " " + status.newest + " is out";
        }
    }
    const std::size_t games = hooks_.games().size();
    if (games == 0) {
        return "Nothing to update";
    }
    return std::to_string(games) + (games == 1 ? " game has" : " games have") + " an update";
}

const std::vector<ui::SettingsCategory>& UpdatesController::tabs() {
    if (!tabs_ || stale_) {
        stale_ = false;
        tabs_.emplace();
        tabs_->push_back(gamesTab());
        if (self_ != nullptr) {
            tabs_->push_back(openSuTab());
        }
    }
    return *tabs_;
}

void UpdatesController::choose(const std::string& tab) {
    if (tab == chosen_) {
        return;
    }
    chosen_ = tab;
    refresh();
}

ui::SettingsCategory UpdatesController::gamesTab() const {
    ui::SettingsCategory tab{std::string{gamesTabId}, "Games", {}};
    for (const GameUpdate& game : hooks_.games()) {
        tab.rows.push_back(ui::makeRow(std::string{gamePrefix} + game.id, RowKind::Action,
                                       game.title, game.store, "Update"));
    }
    if (tab.rows.empty()) {
        tab.rows.push_back(ui::makeRow("games.none", RowKind::Info, "No game has an update",
                                       "Steam, Epic and GOG say when they have a newer build", ""));
    }
    return tab;
}

ui::SettingsCategory UpdatesController::openSuTab() const {
    const update::SelfUpdate::Status status = self_->status();
    ui::SettingsCategory tab{std::string{openSuTabId}, OPENSU_DISPLAY_NAME, {}};
    tab.rows.push_back(ui::makeRow("opensu.running", RowKind::Info, "This build", "",
                                   self_->running().empty() ? "Unknown" : self_->running()));
    tab.rows.push_back(ui::makeRow("opensu.newest", RowKind::Info, "Newest release",
                                   status.updatable ? "" : status.error, newestLine(status)));
    if (status.updatable) {
        tab.rows.push_back(ui::makeRow(updateRowId, RowKind::Action, "Update",
                                       status.step == Step::Failed
                                           ? status.error
                                           : "The system asks before it replaces this build",
                                       updateLine(status)));
    }
    tab.rows.push_back(ui::makeRow(checkRowId, RowKind::Action, "Check now",
                                   "Releases on GitHub", ""));
    return tab;
}

void UpdatesController::run(const std::string& id, int step) {
    if (step != 0) {
        return;
    }
    if (id.starts_with(gamePrefix)) {
        hooks_.updateGame(id.substr(gamePrefix.size()));
    } else if (id == updateRowId && self_ != nullptr) {
        self_->update();
    } else if (id == checkRowId && self_ != nullptr) {
        self_->check();
    }
    refresh();
}

} // namespace opensu::app
