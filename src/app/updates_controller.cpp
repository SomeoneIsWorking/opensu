#include "updates_controller.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

using ui::RowKind;
using Step = update::SelfUpdate::Step;
using OsStep = update::OsImage::Step;
using FlatpakStep = update::FlatpakUpdates::Step;

constexpr std::string_view gamesTabId = "games";
constexpr std::string_view openSuTabId = "opensu";
constexpr std::string_view osTabId = "os";
constexpr std::string_view flatpaksTabId = "flatpaks";
constexpr std::string_view gamePrefix = "game.";
constexpr std::string_view emulatorPrefix = "emulator.";
constexpr const char* gamesAllRowId = "games.all";
constexpr const char* emulatorsAllRowId = "emulators.all";
constexpr const char* emulatorsCheckRowId = "emulators.check";
constexpr const char* updateRowId = "opensu.update";
constexpr const char* checkRowId = "opensu.check";
constexpr const char* osStageRowId = "os.update";
constexpr const char* osCheckRowId = "os.check";
constexpr const char* flatpaksUpdateRowId = "flatpaks.update";
constexpr const char* flatpaksCheckRowId = "flatpaks.check";
/// How much of an image digest a row shows.
constexpr std::size_t digestShown = 12;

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
    case Step::Installing:
    case Step::Installed:
        break;
    }
    return status.newest;
}

/// The Update row's value.
std::string updateLine(const update::SelfUpdate::Status& status,
                       const update::PackageInstaller& installer) {
    switch (status.step) {
    case Step::Downloading:
        return "Downloading " + std::to_string(std::lround(status.fraction * 100.0)) + "%";
    case Step::Installing:
        return std::string{installer.installing()};
    case Step::Failed:
        return "Try again";
    case Step::Unchecked:
    case Step::Checking:
    case Step::Current:
    case Step::Available:
    case Step::Installed:
        break;
    }
    return "Download and install " + status.newest;
}

/// A game or emulator row's button: Update, else how far its update is.
std::string updateButton(const std::optional<std::string>& updating) {
    if (!updating) {
        return "Update";
    }
    if (*updating == "Queued" || *updating == "Paused") {
        return *updating;
    }
    return updating->empty() ? std::string{"Updating"} : "Updating (" + *updating + ")";
}

/// A row's line, with what its update has moved and has left while one runs.
std::string updateLine(const std::string& line, const std::string& amounts) {
    return amounts.empty() ? line : line + "  ·  " + amounts;
}

/// The start of a digest's hex.
std::string shortDigest(const std::string& digest) {
    const std::size_t colon = digest.find(':');
    const std::string hex = colon == std::string::npos ? digest : digest.substr(colon + 1);
    return hex.empty() ? "Unknown" : hex.substr(0, digestShown);
}

/// An image as a row names it: its version, else the start of its digest.
std::string imageName(const update::OsImage::Image& image) {
    return image.version.empty() ? shortDigest(image.digest) : image.version;
}

/// The OS tab's Newest row value.
std::string osNewestLine(const update::OsImage::Status& status) {
    switch (status.step) {
    case OsStep::Unchecked:
        return "Not checked yet";
    case OsStep::Checking:
        return "Checking";
    case OsStep::Current:
        return "The one running";
    case OsStep::Failed:
        return status.available ? imageName(*status.available) : "Unknown";
    case OsStep::Available:
    case OsStep::Staging:
    case OsStep::Staged:
        break;
    }
    return status.available ? imageName(*status.available) : "The one running";
}

} // namespace

void UpdatesController::open(const std::string& tab, const std::string& row) {
    hooks_.show();
    checkAll();
    if (!tab.empty()) {
        choose(tab);
    }
    if (!row.empty()) {
        static_cast<void>(tabs());
        static_cast<void>(navigator_.focus(row));
    }
}

bool UpdatesController::isOpen() const {
    return hooks_.shown();
}

void UpdatesController::checkAll() {
    if (jobs_.self != nullptr && !jobs_.self->status().updatable) {
        jobs_.self->check();
    }
    if (jobs_.os != nullptr) {
        jobs_.os->read();
    }
    if (jobs_.flatpaks != nullptr) {
        jobs_.flatpaks->check();
    }
    refresh();
}

void UpdatesController::refresh() {
    stale_ = true;
    summed_.set(summary());
}

std::string UpdatesController::tab() const {
    if (!isOpen() || !tabs_) {
        return {};
    }
    const auto found = std::ranges::find(*tabs_, chosen_, &ui::SettingsCategory::id);
    return found == tabs_->end() ? std::string{} : found->label;
}

void UpdatesController::service() {
    if (jobs_.self != nullptr) {
        const Step before = jobs_.self->status().step;
        if (jobs_.self->service()) {
            refresh();
            const update::SelfUpdate::Status now = jobs_.self->status();
            if (before == Step::Checking && now.step == Step::Available) {
                hooks_.say(OPENSU_DISPLAY_NAME " " + now.newest + " is out: Downloads › Updates",
                           false);
            } else if (before != Step::Installed && now.step == Step::Installed) {
                hooks_.say(OPENSU_DISPLAY_NAME " " + now.newest + " runs from the next start",
                           false);
            }
        }
    }
    if (jobs_.os != nullptr) {
        const OsStep before = jobs_.os->status().step;
        if (jobs_.os->service()) {
            refresh();
            const update::OsImage::Status now = jobs_.os->status();
            if (before == OsStep::Staging && now.step == OsStep::Staged) {
                hooks_.say("The system update is ready: it runs from the next restart", false);
            } else if (before == OsStep::Staging && now.step == OsStep::Failed) {
                hooks_.say("The system update didn't finish. " + ui::sentence(now.error), true);
            }
        }
    }
    if (jobs_.flatpaks != nullptr && jobs_.flatpaks->service()) {
        refresh();
    }
    // A game's or emulator's update moves on outside the pane: its button follows.
    std::vector<GameUpdate> games = hooks_.games();
    std::vector<EmulatorUpdate> emulators = hooks_.emulators();
    std::string check = hooks_.emulatorCheck();
    if (games != gamesSeen_ || emulators != emulatorsSeen_ || check != emulatorCheckSeen_) {
        gamesSeen_ = std::move(games);
        emulatorsSeen_ = std::move(emulators);
        emulatorCheckSeen_ = std::move(check);
        refresh();
    }
}

std::string countedTab(std::string_view label, std::size_t waiting) {
    std::string text{label};
    if (waiting > 0) {
        text += " (" + std::to_string(waiting) + ")";
    }
    return text;
}

std::size_t UpdatesController::pendingIn(std::string_view tab) const {
    if (tab == gamesTabId) {
        return hooks_.games().size();
    }
    if (tab == emulatorsTabId) {
        return hooks_.emulators().size();
    }
    if (tab == openSuTabId) {
        return jobs_.self != nullptr && jobs_.self->status().updatable ? 1 : 0;
    }
    if (tab == osTabId) {
        return jobs_.os != nullptr && jobs_.os->status().step == OsStep::Available ? 1 : 0;
    }
    if (tab == flatpaksTabId) {
        return jobs_.flatpaks != nullptr ? jobs_.flatpaks->status().apps.size() : 0;
    }
    return 0;
}

std::size_t UpdatesController::pending() const {
    std::size_t count = 0;
    for (const std::string_view tab :
         {gamesTabId, emulatorsTabId, openSuTabId, osTabId, flatpaksTabId}) {
        count += pendingIn(tab);
    }
    return count;
}

std::string UpdatesController::summary() const {
    if (jobs_.self != nullptr) {
        const update::SelfUpdate::Status status = jobs_.self->status();
        if (status.updatable) {
            return OPENSU_DISPLAY_NAME " " + status.newest + " is out";
        }
    }
    const std::size_t count = pending();
    return count == 0 ? "Nothing to update" : ui::seeUpdates(count);
}

std::string UpdatesController::covers() const {
    std::vector<std::string> parts{"Games", "emulators"};
    if (jobs_.self != nullptr) {
        parts.emplace_back(OPENSU_DISPLAY_NAME);
    }
    if (jobs_.os != nullptr) {
        parts.emplace_back("the system");
    }
    if (jobs_.flatpaks != nullptr) {
        parts.emplace_back("Flatpaks");
    }
    std::string text = parts.front();
    for (std::size_t i = 1; i < parts.size(); ++i) {
        text += (i + 1 == parts.size() ? " and " : ", ") + parts[i];
    }
    return text;
}

const std::vector<ui::SettingsCategory>& UpdatesController::tabs() {
    if (!tabs_ || stale_) {
        stale_ = false;
        tabs_.emplace();
        tabs_->push_back(gamesTab());
        tabs_->push_back(emulatorsTab());
        if (jobs_.self != nullptr) {
            tabs_->push_back(openSuTab());
        }
        if (jobs_.os != nullptr) {
            tabs_->push_back(osTab());
        }
        if (jobs_.flatpaks != nullptr) {
            tabs_->push_back(flatpaksTab());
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
    ui::SettingsCategory tab{
        std::string{gamesTabId}, countedTab("Games", pendingIn(gamesTabId)), {}};
    for (const GameUpdate& game : hooks_.games()) {
        tab.rows.push_back(ui::makeRow(std::string{gamePrefix} + game.id, RowKind::Action,
                                       game.title, updateLine(game.store, game.amounts),
                                       updateButton(game.updating)));
    }
    if (tab.rows.empty()) {
        tab.rows.push_back(ui::makeRow("games.none", RowKind::Info, "Every game is up to date",
                                       "Steam, Epic and GOG say when they have a newer build", ""));
    } else {
        tab.rows.insert(tab.rows.begin(), ui::makeRow(gamesAllRowId, RowKind::Action, "Update all",
                                                      "They update one after another",
                                                      "Update " + std::to_string(tab.rows.size())));
    }
    return tab;
}

ui::SettingsCategory UpdatesController::emulatorsTab() const {
    ui::SettingsCategory tab{
        std::string{emulatorsTabId}, countedTab("Emulators", pendingIn(emulatorsTabId)), {}};
    for (const EmulatorUpdate& update : hooks_.emulators()) {
        tab.rows.push_back(
            ui::makeRow(std::string{emulatorPrefix} + update.id, RowKind::Action, update.name,
                        updateLine(update.have + " to " + update.newest, update.amounts),
                        updateButton(update.updating)));
    }
    if (tab.rows.empty()) {
        tab.rows.push_back(
            ui::makeRow("emulators.none", RowKind::Info, "Every emulator is up to date",
                        "The ones " OPENSU_DISPLAY_NAME " downloaded are checked daily", ""));
    } else {
        tab.rows.insert(tab.rows.begin(),
                        ui::makeRow(emulatorsAllRowId, RowKind::Action, "Update all",
                                    "They download one after another",
                                    "Update " + std::to_string(tab.rows.size())));
    }
    if (std::string check = hooks_.emulatorCheck(); !check.empty()) {
        tab.rows.push_back(
            ui::makeRow(emulatorsCheckRowId, RowKind::Action, "Check now", std::move(check), ""));
    }
    return tab;
}

void UpdatesController::updateEmulators() {
    std::size_t queued = 0;
    for (const EmulatorUpdate& update : hooks_.emulators()) {
        // One already downloading counts as queued without asking again.
        const std::string refused =
            update.updating ? std::string{} : hooks_.updateEmulator(update.id);
        if (!refused.empty()) {
            hooks_.say("Couldn't update " + update.name + ". " + ui::sentence(refused), true);
            continue;
        }
        ++queued;
    }
    if (queued > 0) {
        hooks_.say(queued == 1
                       ? std::string{"Updating 1 emulator."}
                       : "Updating " + std::to_string(queued) + " emulators, one after another.",
                   false);
    }
}

ui::SettingsCategory UpdatesController::openSuTab() const {
    const update::SelfUpdate::Status status = jobs_.self->status();
    ui::SettingsCategory tab{
        std::string{openSuTabId}, countedTab(OPENSU_DISPLAY_NAME, pendingIn(openSuTabId)), {}};
    tab.rows.push_back(
        ui::makeRow("opensu.running", RowKind::Info, "This build", "",
                    jobs_.self->running().empty() ? "Unknown" : jobs_.self->running()));
    if (status.step == Step::Installed) {
        tab.rows.push_back(ui::makeRow("opensu.installed", RowKind::Info, "Installed",
                                       "Runs from " OPENSU_DISPLAY_NAME "'s next start",
                                       status.newest));
    } else {
        tab.rows.push_back(ui::makeRow("opensu.newest", RowKind::Info, "Newest release",
                                       status.updatable ? "" : status.error, newestLine(status)));
    }
    if (status.updatable) {
        tab.rows.push_back(ui::makeRow(updateRowId, RowKind::Action, "Update",
                                       status.step == Step::Failed
                                           ? status.error
                                           : std::string{jobs_.self->installer().note()},
                                       updateLine(status, jobs_.self->installer())));
    }
    tab.rows.push_back(
        ui::makeRow(checkRowId, RowKind::Action, "Check now", "Releases on GitHub", ""));
    return tab;
}

ui::SettingsCategory UpdatesController::osTab() const {
    const update::OsImage::Status status = jobs_.os->status();
    ui::SettingsCategory tab{std::string{osTabId}, countedTab("System", pendingIn(osTabId)), {}};
    tab.rows.push_back(
        ui::makeRow("os.running", RowKind::Info, "Running", status.booted.digest,
                    status.step == OsStep::Unchecked ? "Unknown" : imageName(status.booted)));
    tab.rows.push_back(ui::makeRow("os.newest", RowKind::Info, "Newest image",
                                   status.step == OsStep::Failed ? status.error
                                   : status.available            ? status.available->digest
                                                                 : std::string{},
                                   osNewestLine(status)));
    if (status.staged) {
        tab.rows.push_back(
            ui::makeRow("os.staged", RowKind::Info, "Staged",
                        "Image " + shortDigest(status.staged->digest) +
                            " runs from the next restart, and nothing restarts by itself",
                        imageName(*status.staged)));
    }
    if (status.step == OsStep::Available || status.step == OsStep::Staging) {
        tab.rows.push_back(ui::makeRow(
            osStageRowId, RowKind::Action, "Update",
            "Downloads the image now, and it runs from the next restart",
            status.step == OsStep::Staging
                ? std::string{"Downloading"}
                : "Stage " + (status.available ? imageName(*status.available) : std::string{})));
    }
    tab.rows.push_back(
        ui::makeRow(osCheckRowId, RowKind::Action, "Check now", "The image's origin", ""));
    return tab;
}

ui::SettingsCategory UpdatesController::flatpaksTab() const {
    const update::FlatpakUpdates::Status status = jobs_.flatpaks->status();
    ui::SettingsCategory tab{
        std::string{flatpaksTabId}, countedTab("Flatpaks", pendingIn(flatpaksTabId)), {}};
    for (const update::FlatpakUpdates::App& app : status.apps) {
        tab.rows.push_back(
            ui::makeRow("flatpak." + app.id + "//" + app.branch, RowKind::Info, app.name,
                        app.branch.empty() ? app.id : app.id + " · " + app.branch, app.version));
    }
    if (!status.apps.empty()) {
        tab.rows.push_back(ui::makeRow(
            flatpaksUpdateRowId, RowKind::Action, "Update all",
            status.step == FlatpakStep::Failed ? status.error : "Your own Flatpaks only",
            status.step == FlatpakStep::Updating ? std::string{"Updating"}
                                                 : "Update " + std::to_string(status.apps.size())));
    } else {
        const bool listed = status.step == FlatpakStep::Current;
        tab.rows.push_back(ui::makeRow(
            "flatpaks.none", RowKind::Info,
            listed ? "Every Flatpak is up to date"
                   : (status.step == FlatpakStep::Failed ? "Flatpak cannot be asked" : "Checking"),
            status.error, ""));
    }
    tab.rows.push_back(ui::makeRow(flatpaksCheckRowId, RowKind::Action, "Check now",
                                   "Your Flatpaks' remotes", ""));
    return tab;
}

void UpdatesController::run(const std::string& id, int step) {
    if (step != 0) {
        return;
    }
    if (id == gamesAllRowId) {
        hooks_.updateGames();
    } else if (id == emulatorsAllRowId) {
        updateEmulators();
    } else if (id == emulatorsCheckRowId) {
        hooks_.checkEmulators();
    } else if (id.starts_with(emulatorPrefix)) {
        const std::string emulator = id.substr(emulatorPrefix.size());
        const std::vector<EmulatorUpdate> updates = hooks_.emulators();
        const auto found = std::ranges::find(updates, emulator, &EmulatorUpdate::id);
        if (found != updates.end() && found->updating) {
            // Already on its way: show where it runs.
            hooks_.openDownload(emulator, true);
            return;
        }
        if (const std::string refused = hooks_.updateEmulator(emulator); !refused.empty()) {
            hooks_.say(ui::sentence(refused), true);
        }
    } else if (id.starts_with(gamePrefix)) {
        const std::string game = id.substr(gamePrefix.size());
        const std::vector<GameUpdate> updates = hooks_.games();
        const auto found = std::ranges::find(updates, game, &GameUpdate::id);
        if (found != updates.end() && found->updating) {
            hooks_.openDownload(game, false);
            return;
        }
        hooks_.updateGame(game);
    } else if (id == updateRowId && jobs_.self != nullptr) {
        jobs_.self->update();
    } else if (id == checkRowId && jobs_.self != nullptr) {
        jobs_.self->check();
    } else if (id == osStageRowId && jobs_.os != nullptr) {
        jobs_.os->update();
    } else if (id == osCheckRowId && jobs_.os != nullptr) {
        jobs_.os->check();
    } else if (id == flatpaksUpdateRowId && jobs_.flatpaks != nullptr) {
        jobs_.flatpaks->update();
    } else if (id == flatpaksCheckRowId && jobs_.flatpaks != nullptr) {
        jobs_.flatpaks->check();
    }
    refresh();
}

} // namespace opensu::app
