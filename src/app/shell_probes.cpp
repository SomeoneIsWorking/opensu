// shell_probes — the control channel's probes, run on the main loop: each does by name what the
// player's buttons do, through the same owners (details' Play, Guide › Close game, the search,
// Settings, Preferences), so a run can drive and check the shell without walking its screens.
#include <algorithm>
#include <array>
#include <cctype>
#include <iterator>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "library/launch_options.hpp"
#include "library/linked_play.hpp"
#include "library/shelf.hpp"
#include "shell_app.hpp"

#include <charconv>

namespace opensu::app {
namespace {

using json = nlohmann::json;

ControlAnswer done(const json& body) {
    return {.status = 200, .body = body.dump()};
}

ControlAnswer refused(int status, std::string reason) {
    return {.status = status, .body = std::move(reason)};
}

/// A row and how far to step it.
struct RowStep {
    std::string id;
    int step{0};
};

/// "system.powerProfile 1"; nothing when no step follows the row.
std::optional<RowStep> rowStepOf(const std::string& argument) {
    const std::size_t space = argument.rfind(' ');
    if (space == std::string::npos) {
        return std::nullopt;
    }
    RowStep row{.id = argument.substr(0, space)};
    const char* const last = argument.data() + argument.size();
    const auto [end, error] = std::from_chars(argument.data() + space + 1, last, row.step);
    return error == std::errc{} && end == last ? std::optional{std::move(row)} : std::nullopt;
}

json foldersJson(const library::PlayerFolders& folders) {
    json list = json::array();
    for (const library::PlayerFolder& folder : folders.all()) {
        list.push_back({{"id", folder.id},
                        {"name", folder.name},
                        {"icon", folder.icon},
                        {"parent", folder.parent},
                        {"path", folders.path(folder.id)},
                        {"rule", library::spelling(folder.filter)},
                        {"games", folder.games},
                        {"removed", folder.removed}});
    }
    return {{"folders", list}, {"tabs", folders.tabs()}};
}

bool sameWords(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](char x, char y) {
        return std::tolower(static_cast<unsigned char>(x)) ==
               std::tolower(static_cast<unsigned char>(y));
    });
}

bool holdsWords(std::string_view text, std::string_view part) {
    return !std::ranges::search(text, part, [](char x, char y) {
                return std::tolower(static_cast<unsigned char>(x)) ==
                       std::tolower(static_cast<unsigned char>(y));
            }).empty();
}

/// The words of `text` between ` > `, each trimmed of spaces.
std::vector<std::string> steps(std::string_view text) {
    std::vector<std::string> out;
    for (std::size_t start = 0;;) {
        const std::size_t at = text.find('>', start);
        std::string_view part =
            text.substr(start, at == std::string_view::npos ? text.npos : at - start);
        while (!part.empty() && part.front() == ' ') {
            part.remove_prefix(1);
        }
        while (!part.empty() && part.back() == ' ') {
            part.remove_suffix(1);
        }
        out.emplace_back(part);
        if (at == std::string_view::npos) {
            return out;
        }
        start = at + 1;
    }
}

/// The details rows that open a page of their own rather than act.
bool opensPage(std::string_view row) {
    return row == ui::detailsMoreId || row == ui::detailsPortsId || row == ui::detailsPortOfId ||
           row == ui::detailsSettingsId || row == ui::detailsEmulatorId ||
           row == ui::detailsArtworkId || row == ui::detailsControlsId ||
           row == ui::detailsMatchId || row == ui::detailsSavesId || row == ui::detailsWorkshopId ||
           row == ui::detailsModsId || row == ui::detailsAchievementsId;
}

} // namespace

std::optional<std::size_t> ShellApp::tileOfGame(const std::string& id) const {
    const library::Game* own = ownGame(id);
    const std::vector<library::Game> copies =
        own == nullptr ? std::vector<library::Game>{} : library::copiesOf(library_.games(), *own);
    const std::vector<ui::Tile>& tiles = shell_.shelf().tiles();
    for (std::size_t index = 0; index < tiles.size(); ++index) {
        const auto* game = std::get_if<library::Game>(&tiles[index].item);
        if (game != nullptr &&
            (game->id == id ||
             std::ranges::find(copies, game->id, &library::Game::id) != copies.end())) {
            return index;
        }
    }
    return std::nullopt;
}

std::variant<std::string, ControlAnswer> ShellApp::probeGame(const std::string& named) const {
    if (ownGame(named) != nullptr) {
        return named;
    }
    std::vector<const library::Game*> whole;
    std::vector<const library::Game*> holding;
    for (const library::Game& game : library_.games()) {
        if (sameWords(game.title, named)) {
            whole.push_back(&game);
        } else if (holdsWords(game.title, named)) {
            holding.push_back(&game);
        }
    }
    std::vector<const library::Game*> found = whole.empty() ? holding : whole;
    // A title on this machine and a paired openSU's copy of it: this machine's, and of
    // several here the installed one.
    const auto narrow = [&found](auto keep) {
        std::vector<const library::Game*> kept;
        std::ranges::copy_if(found, std::back_inserter(kept), keep);
        if (!kept.empty()) {
            found = std::move(kept);
        }
    };
    narrow([](const library::Game* game) {
        return game->hostId.empty();
    });
    narrow([](const library::Game* game) {
        return game->installed;
    });
    if (found.size() == 1) {
        return found.front()->id;
    }
    if (found.empty()) {
        return refused(404, "no game " + named + ", by id or title");
    }
    std::string reason = named + " names " + std::to_string(found.size()) + " games:";
    for (std::size_t index = 0; index < found.size() && index < 8; ++index) {
        reason.append(index == 0 ? " " : "; ")
            .append(found[index]->title)
            .append(" (")
            .append(found[index]->id)
            .append(")");
    }
    return refused(409, reason);
}

std::optional<ControlAnswer> ShellApp::openDetailsOf(const std::string& id) {
    const library::Game* own = ownGame(id);
    if (own == nullptr) {
        return refused(404, "no game " + id);
    }
    closePages();
    std::optional<std::size_t> tile = tileOfGame(id);
    if (!tile) {
        // Off this shelf: searched for by its title, as the player would find it.
        search_.edit(own->title);
        tile = tileOfGame(id);
    }
    if (!tile) {
        return refused(404, id + " has no tile, even searched for by its title");
    }
    shell_.home().focusTile(*tile);
    details_.open();
    return std::nullopt;
}

ControlAnswer ShellApp::runInstallProbe(const ControlCommand& command) {
    using Kind = ControlCommand::Kind;
    if (command.kind == Kind::InstallGames) {
        for (const InstallElsewhere::Device& device : installElsewhere_.devices()) {
            if (device.host.id == command.argument ||
                sameWords(device.host.name, command.argument)) {
                openSettingsAt(devicesPairedPage);
                static_cast<void>(installGames_.open(device.host.id));
                return done({{"installGames", device.host.name}});
            }
        }
        return refused(404, "no device " + command.argument +
                                " in reach lets this one install games there");
    }
    const std::vector<std::string> parts = steps(command.argument);
    if (parts.size() != 2 || parts[0].empty() || parts[1].empty()) {
        return refused(400, "body must be a paired device and a game, ` > ` between them: "
                            "Fedora > I Am Fish");
    }
    if (command.kind == Kind::InstallOnCancel) {
        for (const InstallElsewhere::Job& job : installElsewhere_.jobs()) {
            if ((job.hostId == parts[0] || sameWords(job.hostName, parts[0])) &&
                (job.status.game == parts[1] || sameWords(job.status.title, parts[1])) &&
                !lan::wire::isOver(job.status.stage)) {
                installElsewhere_.cancel(elsewhereId(job.hostId, job.status.game));
                return done({{"cancelling", job.status.game}, {"on", job.hostName}});
            }
        }
        return refused(404, "no install of " + parts[1] + " is under way on " + parts[0]);
    }
    std::string why;
    const std::optional<InstallElsewhere::Target> target =
        installElsewhere_.named(parts[0], parts[1], why);
    if (!target) {
        return refused(404, why);
    }
    installElsewhere_.install(target->host, target->gameId, target->title);
    return done({{"asked", target->gameId}, {"on", target->host.name}});
}

ControlAnswer ShellApp::runProbe(const ControlCommand& command) {
    // A probe finds its tile as the one before it left the shelf.
    homeShelf_.catchUp();
    using Kind = ControlCommand::Kind;
    std::string argument = command.argument;
    std::string setting;
    if (command.kind == Kind::OpenGameSettings) {
        const std::vector<std::string> parts = steps(argument);
        argument = parts.front();
        setting = parts.size() > 1 ? parts[1] : std::string{};
    }
    if (command.kind == Kind::LaunchGame || command.kind == Kind::OpenDetails ||
        command.kind == Kind::OpenGameSettings) {
        std::variant<std::string, ControlAnswer> game = probeGame(argument);
        if (auto* refusal = std::get_if<ControlAnswer>(&game)) {
            return *refusal;
        }
        argument = std::get<std::string>(game);
    }
    switch (command.kind) {
    case Kind::LaunchGame: {
        // A paired openSU's copy named by its id plays from there, not the tile's top copy.
        const library::Game* named = ownGame(argument);
        std::optional<library::Game> game = named != nullptr && !named->hostId.empty()
                                                ? std::optional{*named}
                                                : shownGame(argument);
        if (!game && named != nullptr) {
            game = *named;
        }
        if (!game) {
            return refused(404, "no game " + argument);
        }
        if (launches_.runs(*game)) {
            return refused(409, game->title + " is running already");
        }
        // Details' Play button, which offers the install of a game that is not installed.
        if (!game->installed) {
            panels_.offerInstall(*game);
            return refused(409, game->title + " is not installed; its install was offered");
        }
        if (!launch(*game, LaunchRequest{.profile = profiles_.book().active().id})) {
            return refused(409, "the launch was refused; /state's toast says why");
        }
        return done({{"launching", game->id}});
    }
    case Kind::PlayGame:
        play_ = argument;
        window_->raise();
        return done({{"playing", argument}});
    case Kind::AddGame:
        add_ = argument;
        window_->raise();
        return done({{"adding", argument}});
    case Kind::CloseGame: {
        // Guide › Close game, past its question.
        if (remotePlay_.streaming()) {
            remotePlay_.end();
            return done({{"closed", "remote play"}});
        }
        if (argument.empty() && !launches_.running()) {
            return refused(409, "no game is running");
        }
        const std::string id = argument.empty() ? launches_.front().id : argument;
        if (!closeGameHere(id)) {
            return refused(404, "no running game " + id);
        }
        return done({{"closed", id}});
    }
    case Kind::FrontGame: {
        // Now playing's Resume on a game here.
        if (!resumeGameHere(argument)) {
            return refused(404, "no running game " + argument);
        }
        return done({{"front", argument}});
    }
    case Kind::SuspendGame: {
        if (!suspendGameHere(argument)) {
            return refused(409, "no game " + argument + " that can suspend itself runs");
        }
        return done({{"suspending", argument}});
    }
    case Kind::OpenThemes: {
        // As the player reaches it: Settings › Appearance, then its row.
        const std::string row{InterfaceThemeSettings::getMoreId};
        if (!themes_.isOpen()) {
            closePages();
            settingsScreen_.reread();
            settingsScreen_.openAt("appearance", row);
            settingsScreen_.run(row, 0);
        }
        if (!argument.empty() && !themes_.details(argument)) {
            std::string ids;
            for (const OfferedTheme& each : themes_.themes()) {
                ids += (ids.empty() ? "" : ", ") + each.theme.id;
            }
            return refused(404, "no theme " + argument + " to get; there are: " + ids);
        }
        return done({{"themes", themes_.themes().size()},
                     {"status", themes_.status()},
                     {"updates", themes_.updates()}});
    }
    case Kind::OpenGiveaways:
        if (!giveaways_.isOpen()) {
            closePages();
            giveaways_.open();
        }
        return done({});
    case Kind::OpenFriends:
        if (!friends_.isOpen()) {
            closePages();
            friends_.open();
        }
        if (!argument.empty()) {
            if (friendsService_.state().get().find(argument) == nullptr) {
                return refused(404, "no friend " + argument);
            }
            friends_.openFriend(argument);
        }
        return done({{"friends", friendsService_.state().get().friends.size()}});
    case Kind::OpenDetails:
    case Kind::OpenGameSettings: {
        if (std::optional<ControlAnswer> refusal = openDetailsOf(argument)) {
            return *refusal;
        }
        if (command.kind == Kind::OpenGameSettings) {
            // Details' Game settings row.
            details_.openPage(ui::copyRowId(argument, ui::detailsSettingsId));
            if (setting.empty()) {
                return done({{"gameSettings", argument}});
            }
            const auto* page =
                dynamic_cast<const LayeredEditor*>(shell_.screens().navigator().top());
            if (page == nullptr || !page->openSetting(setting)) {
                return refused(404, "its settings have no " + setting);
            }
            return done({{"gameSettings", argument}});
        }
        return done({{"details", argument}});
    }
    case Kind::DetailsRow: {
        const std::vector<std::string> parts = steps(argument);
        if (parts.size() < 2 || parts.front().empty()) {
            return refused(400, "body must be a game, then rows, ` > ` between them: "
                                "Dust > more > uninstall");
        }
        std::variant<std::string, ControlAnswer> game = probeGame(parts.front());
        if (auto* refusal = std::get_if<ControlAnswer>(&game)) {
            return *refusal;
        }
        const std::string id = std::get<std::string>(game);
        if (std::optional<ControlAnswer> refusal = openDetailsOf(id)) {
            return *refusal;
        }
        json picked = json::array();
        for (std::size_t index = 1; index < parts.size(); ++index) {
            std::string row = parts[index];
            if (!row.starts_with("details.")) {
                row.insert(0, "details.");
            }
            if (!details_.hasRow(row)) {
                return refused(404, "the page of " + parts.front() + " has no row " + row);
            }
            // A on the row: a page row opens its page, any other row acts.
            if (opensPage(row)) {
                details_.openPage(ui::copyRowId(id, row));
            } else {
                details_.run(ui::copyRowId(id, row), 0);
            }
            picked.push_back(row);
        }
        return done({{"details", id}, {"rows", picked}});
    }
    case Kind::GameSetting: {
        const std::vector<std::string> parts = steps(argument);
        if (parts.size() != 3 || parts[0].empty() || parts[1].empty() || parts[2].empty()) {
            return refused(400, "body must be a game, a key and a value, ` > ` between them: "
                                "Super Metroid > scaling.sharpness > 40");
        }
        std::variant<std::string, ControlAnswer> found = probeGame(parts[0]);
        if (auto* refusal = std::get_if<ControlAnswer>(&found)) {
            return *refusal;
        }
        const library::Game* game = ownGame(std::get<std::string>(found));
        if (game == nullptr) {
            return refused(404, "no such game");
        }
        if (parts[1] == library::launchOptionsKey) {
            if (!library::takesLaunchOptions(*game)) {
                return refused(404, game->title + " takes no launch options");
            }
            if (const std::optional<std::string> refusal = library::keepLaunchOptions(
                    gameSettings_.layers(), *game, parts[2] == "default" ? "" : parts[2])) {
                return refused(400, *refusal);
            }
            gameSettings_.save();
            return done({{"game", game->id}, {"key", parts[1]}, {"value", parts[2]}});
        }
        const EditorContext context = layered_.forGame(*game);
        if (layered_.schemaOf(context).find(parts[1]) == nullptr) {
            return refused(404, parts[1] + " is no setting " + game->title + " offers");
        }
        const settings::Layer& own = context.scopes.back();
        if (parts[2] == "default") {
            layered_.remove(own, parts[1]);
        } else {
            layered_.set(context, own, parts[1], parts[2]);
        }
        return done({{"game", game->id}, {"key", parts[1]}, {"value", parts[2]}});
    }
    case Kind::Search: {
        closePages();
        search_.open();
        search_.edit(argument);
        return done({{"search", search_.text()}, {"results", search_.results().size()}});
    }
    case Kind::SearchClose: {
        if (!search_.isOpen()) {
            return refused(409, "the search is not open");
        }
        search_.close();
        return done({{"closed", "search"}});
    }
    case Kind::OpenSettings: {
        // As opening Settings does, so the categories are the ones it would show.
        settingsScreen_.reread();
        const std::string_view whole{argument};
        const std::size_t slash = whole.find('/');
        const std::string_view wantedCategory = whole.substr(0, slash);
        const std::string_view wantedRow =
            slash == std::string_view::npos ? std::string_view{} : whole.substr(slash + 1);
        // The list first, for the groups; then every page, which one may hold.
        if (DevicesController::isPadPage(argument)) {
            closePages();
            settingsScreen_.openAt(devicesControllersPage, {}, {argument});
            return done({{"settings", argument}});
        }
        std::vector<ui::SettingsCategory> known = settingsScreen_.categories();
        std::ranges::copy(settingsScreen_.everyPage(), std::back_inserter(known));
        for (const ui::SettingsCategory& category : known) {
            const auto other = std::ranges::find_if(category.alsoCalled,
                                                    [&wantedCategory](const ui::OtherName& also) {
                                                        return sameWords(also.name, wantedCategory);
                                                    });
            if (category.id != wantedCategory && !sameWords(category.label, wantedCategory) &&
                other == category.alsoCalled.end()) {
                continue;
            }
            const std::string categoryId = category.id;
            const std::string meant = other != category.alsoCalled.end() ? other->row : "";
            if (wantedRow.empty()) {
                closePages();
                settingsScreen_.openAt(categoryId, meant);
                return done({{"settings", categoryId}});
            }
            for (const ui::SettingsRow& row : category.rows) {
                if (row.id == wantedRow || sameWords(row.label, wantedRow)) {
                    const std::string rowId = row.id;
                    closePages();
                    settingsScreen_.openAt(categoryId, rowId);
                    return done({{"settings", categoryId}, {"row", rowId}});
                }
            }
            std::string rows;
            for (const ui::SettingsRow& row : category.rows) {
                rows += (rows.empty() ? "" : ", ") + row.label;
            }
            return refused(404, "Settings › " + category.label + " has no row " +
                                    std::string{wantedRow} + "; its rows: " + rows);
        }
        std::string categories;
        for (const ui::SettingsCategory& category : settingsScreen_.everyPage()) {
            categories += (categories.empty() ? "" : ", ") + category.label;
        }
        return refused(404, "Settings has no category " + std::string{wantedCategory} +
                                "; its categories: " + categories);
    }
    case Kind::InstallOn:
    case Kind::InstallOnCancel:
    case Kind::InstallGames:
        return runInstallProbe(command);
    case Kind::LookAnswer: {
        if (argument != "download" && argument != "not now") {
            return refused(400, "body must be download or not now");
        }
        if (!lookParts_.answerOpen(argument == "download")) {
            return refused(409, "nothing is asked about a visual preset");
        }
        return done({{"answered", argument}});
    }
    case Kind::ScreenPick: {
        gpu2d::ui::Navigator& navigator = shell_.screens().navigator();
        if (!navigator.focus(argument)) {
            return refused(404, "the screen on top has no widget " + argument + " to focus");
        }
        static_cast<void>(navigator.act(gpu2d::ui::Action::Accept));
        return done({{"picked", argument}});
    }
    case Kind::OpenUpdates: {
        const std::string_view whole{argument};
        const std::size_t slash = whole.find('/');
        const std::string_view wantedTab = whole.substr(0, slash);
        const std::string_view wantedRow =
            slash == std::string_view::npos ? std::string_view{} : whole.substr(slash + 1);
        // As the player reaches it: Settings › System › About, then its Updates row.
        closePages();
        settingsScreen_.reread();
        settingsScreen_.openAt(std::string{aboutCategoryId}, std::string{updatesRowId});
        settingsScreen_.run(std::string{updatesRowId}, 0);
        std::string tabs;
        for (const ui::SettingsCategory& tab : updatesScreen_.tabs()) {
            tabs += (tabs.empty() ? "" : ", ") + tab.label;
            // A tab with updates waiting ends its label in their number.
            const std::string_view name =
                std::string_view{tab.label}.substr(0, tab.label.find(" ("));
            if (tab.id != wantedTab && !sameWords(name, wantedTab)) {
                continue;
            }
            const std::string tabId = tab.id;
            std::string rowId;
            std::string rows;
            for (const ui::SettingsRow& row : tab.rows) {
                rows += (rows.empty() ? "" : ", ") + row.label;
                if (!wantedRow.empty() && rowId.empty() &&
                    (row.id == wantedRow || sameWords(row.label, wantedRow))) {
                    rowId = row.id;
                }
            }
            if (!wantedRow.empty() && rowId.empty()) {
                return refused(404, "Updates › " + tab.label + " has no row " +
                                        std::string{wantedRow} + "; its rows: " + rows);
            }
            updatesScreen_.open(tabId, rowId);
            if (!rowId.empty()) {
                updatesScreen_.run(rowId, 0);
            }
            return done({{"updates", tabId}, {"row", rowId}});
        }
        return refused(404, "Updates has no tab " + std::string{wantedTab} + "; its tabs: " + tabs);
    }
    case Kind::GetSettings:
        return {.status = 200, .body = settings::toText(preferences_.values())};
    case Kind::SetSettings: {
        settings::Settings& values = preferences_.values();
        const settings::Settings before = values;
        std::string error;
        if (!settings::patch(values, argument, error, machineChordButton_)) {
            return refused(400, error);
        }
        // As the Settings screen applies a change.
        preferences_.save();
        applyLayout();
        integrations_.choose(values.integrations);
        applyIntegrations();
        ringLights_.applySaved();
        if (values.romFolders != before.romFolders || values.gameFolders != before.gameFolders ||
            values.steamRoots != before.steamRoots) {
            libraryFoldersChanged();
        }
        return {.status = 200, .body = settings::toText(values)};
    }
    case Kind::LibraryAdd: {
        // Library's Add tile, then the row.
        std::string rows;
        for (const ui::SettingsRow& row : libraryAdditions_.page().rows) {
            if (row.id != argument) {
                rows += (rows.empty() ? "" : ", ") + row.id;
                continue;
            }
            closePages();
            libraryAdditions_.press("add");
            libraryAdditions_.run(argument, 0);
            const gpu2d::ui::Screen* top = shell_.screens().navigator().top();
            return done({{"added", argument}, {"top", top == nullptr ? "" : top->id()}});
        }
        return refused(404, "Library's Add page has no row " + argument + "; its rows: " + rows);
    }
    case Kind::LibraryConfigure: {
        const std::optional<library::Source> source = library::sourceOfKey(argument);
        if (!source) {
            return refused(404, "no store " + argument);
        }
        closePages();
        settingsScreen_.configure(library::Launcher{.source = *source});
        const gpu2d::ui::Screen* top = shell_.screens().navigator().top();
        return done({{"configured", argument}, {"top", top == nullptr ? "" : top->id()}});
    }
    case Kind::WizardPick: {
        const gpu2d::ui::Screen* top = shell_.screens().navigator().top();
        if (top == nullptr || !top->id().starts_with("wizard/")) {
            return refused(409, "no step of the integration wizard is on top");
        }
        integrationWizard_.run(argument, 0);
        const gpu2d::ui::Screen* now = shell_.screens().navigator().top();
        return done({{"picked", argument}, {"top", now == nullptr ? "" : now->id()}});
    }
    case Kind::OpenQuickSettings: {
        const bool customize = argument == "customize";
        std::size_t tab = 0;
        if (argument == "game") {
            tab = quickLayout_.gameTab();
        } else if (!customize && !argument.empty()) {
            const std::size_t count = quickLayout_.layout().tabs.size();
            const auto [end, error] =
                std::from_chars(argument.data(), argument.data() + argument.size(), tab);
            if (error != std::errc{} || end != argument.data() + argument.size() || tab == 0 ||
                tab > count) {
                return refused(404, "Quick settings has tabs 1 to " + std::to_string(count) +
                                        ", and game");
            }
            --tab;
        }
        guideMenu_.close();
        quickPanel_.open(tab, customize);
        return done({{"tab", tab + 1}, {"customize", customize}});
    }
    case Kind::QuickRow: {
        if (!quickPanel_.isOpen()) {
            return refused(409, "Quick settings is not open");
        }
        const std::optional<RowStep> row = rowStepOf(argument);
        if (!row) {
            return refused(400, "the body is a row id and a step, such as system.powerProfile 1");
        }
        quickPanel_.run(row->id, row->step);
        return done({{"row", row->id}, {"step", row->step}});
    }
    case Kind::GuidePick: {
        const bool opened = !guideMenu_.isOpen();
        if (opened) {
            guideMenu_.toggle();
        }
        std::vector<ui::SettingsRow> rows = guideMenu_.places();
        for (const char* group : {"consoles", "stores"}) {
            std::ranges::move(guideMenu_.placesUnder(group), std::back_inserter(rows));
        }
        std::ranges::move(guideMenu_.power(), std::back_inserter(rows));
        // Players' rows, Continue here and Kick, as that page shows them.
        std::ranges::move(guideMenu_.players(), std::back_inserter(rows));
        std::ranges::move(guideMenu_.windows(), std::back_inserter(rows));
        std::string listed;
        for (const ui::SettingsRow& row : rows) {
            if (row.kind == ui::RowKind::Heading) {
                continue;
            }
            if (row.id == argument || sameWords(row.label, argument)) {
                const std::string id = row.id;
                if (row.kind == ui::RowKind::Page) {
                    guideMenu_.openPage(id);
                } else {
                    guideMenu_.run(id, 0);
                }
                return done({{"guide", id}});
            }
            listed += (listed.empty() ? "" : ", ") + row.label;
        }
        if (opened) {
            guideMenu_.close();
        }
        return refused(404, "The Guide menu has " + listed);
    }
    case Kind::KeyboardType: {
        if (!keyboardPad_.isOpen() && !shell_.touchKeyboard().isOpen()) {
            return refused(409, "the on-screen keyboard is not open");
        }
        keyboardPad_.type(argument);
        return done({{"typed", argument}, {"overGame", keyboardPad_.overGame()}});
    }
    case Kind::KeyboardSettings: {
        if (!keyboardPad_.isOpen()) {
            return refused(409, "the on-screen keyboard is not open");
        }
        // In `ui::KeyboardSettingsPart` order.
        constexpr std::array<std::string_view, ui::keyboardSettingsParts> names{
            "toggle", "smaller", "larger", "daisy", "regular", "english", "turkish"};
        const auto named = std::ranges::find(names, std::string_view{argument});
        if (named == names.end()) {
            return refused(404, "the keyboard's settings have toggle, smaller, larger, daisy, "
                                "regular, english and turkish");
        }
        const ui::OnScreenKeyboard& keyboard = shell_.keyboard();
        if (named != names.begin() && !keyboard.settingsOpen()) {
            return refused(409, "the keyboard's settings are not open; toggle opens them");
        }
        keyboardPad_.press(static_cast<ui::KeyboardSettingsPart>(named - names.begin()));
        return done({{"open", keyboard.settingsOpen()},
                     {"size", keyboard.size()},
                     {"style", std::string{input::key(keyboard.style())}},
                     {"language", std::string{input::key(keyboard.language())}}});
    }
    case Kind::MappingOpen: {
        if (sameWords(argument, "guide chords") || sameWords(argument, "global") ||
            argument.starts_with("emulator:")) {
            // Settings › Devices › Buttons and shortcuts, then the row that opens it.
            const std::string row = sameWords(argument, "global") ? "mapping.global"
                                    : sameWords(argument, "guide chords")
                                        ? "mapping.guideChords"
                                        : "mapping.emulator." + argument.substr(9);
            closePages();
            settingsScreen_.reread();
            settingsScreen_.openAt(devicesButtonsPage, argument.starts_with("emulator:")
                                                           ? std::string{"mapping.emulators"}
                                                           : row);
            mappings_.runSetting(row, 0);
            if (!mappings_.active()) {
                return refused(404, "no mapping " + argument);
            }
            return done({{"mapping", shell_.mappingPage().title()}});
        }
        std::variant<std::string, ControlAnswer> game = probeGame(argument);
        if (auto* refusal = std::get_if<ControlAnswer>(&game)) {
            return *refusal;
        }
        const std::string id = std::get<std::string>(game);
        if (std::optional<ControlAnswer> refusal = openDetailsOf(id)) {
            return *refusal;
        }
        // The details page's Controls row.
        mappings_.openGame(*ownGame(id));
        return done({{"mapping", shell_.mappingPage().title()}});
    }
    case Kind::MappingPick: {
        if (!mappings_.active()) {
            return refused(409, "the mapping card is not open");
        }
        std::vector<std::string> parts = steps(argument);
        gamepad::Button with = gamepad::Button::A;
        if (parts.size() == 2 && (parts[1] == "remove" || parts[1] == "off")) {
            with = parts[1] == "remove" ? gamepad::Button::X : gamepad::Button::Y;
            parts.pop_back();
        }
        if (!mappings_.runItem(parts.front(), with)) {
            std::string items;
            for (const ui::MappingItem& item : shell_.mappingPage().items()) {
                items += (items.empty() ? "" : ", ") + item.id;
            }
            for (const ui::MappingItem& row : shell_.mappingPage().panelRows()) {
                if (!row.heading) {
                    items += ", " + row.id;
                }
            }
            return refused(404, "the mapping card has no item " + parts.front() +
                                    "; its items: " + items);
        }
        ui::MappingPage& page = shell_.mappingPage();
        // A picker of one tab is on it already.
        const bool onlyTab =
            parts.size() > 1 && page.picker().tabs.size() == 1 && page.picker().tabs[0] == parts[1];
        if (parts.size() > 1 && !onlyTab && page.tabName() != parts[1] && !page.showTab(parts[1])) {
            std::string tabs;
            for (const std::string& tab : page.picker().tabs) {
                tabs += (tabs.empty() ? "" : ", ") + tab;
            }
            return refused(404, "the picker has no tab " + parts[1] + "; its tabs: " + tabs);
        }
        if (parts.size() > 2) {
            if (!page.focusChoice(parts[2])) {
                std::string tiles;
                for (const ui::MappingChoice& choice : page.picker().choices) {
                    if (ui::onTab(choice, page.tab())) {
                        tiles += (tiles.empty() ? "" : ", ") + choice.label;
                    }
                }
                return refused(404, "the tab has no tile " + parts[2] + "; its tiles: " + tiles);
            }
            // A on the tile picks it.
            mappings_.act(gamepad::Button::A);
            const ui::MappingItem* item =
                page.panelItem() != nullptr ? page.panelItem() : page.focused();
            return done({{"mapping", page.state()},
                         {"chosen", parts[2]},
                         {"item", item == nullptr ? std::string{} : item->id},
                         {"value", item == nullptr ? std::string{} : item->value}});
        }
        return done(
            {{"mapping", page.state()}, {"tab", page.tabName()}, {"focus", page.focusName()}});
    }
    case Kind::BrowserOpen: {
        std::string failure;
        if (!openWebPage(argument, {}, {}, failure)) {
            return refused(409, failure);
        }
        return done({{"opened", argument}});
    }
    case Kind::SignInStart: {
        const std::string refusal = startSignIn(argument == "gog" ? Store::Gog : Store::Epic);
        if (!refusal.empty()) {
            return refused(409, refusal);
        }
        return done({{"store", argument}, {"browser", browserInFront()}});
    }
    case Kind::CoversWeb: {
        if (!covers_.picker().isOpen()) {
            return refused(409, "Choose artwork is not open");
        }
        if (!covers_.picker().searchesWeb()) {
            return refused(409, "there is no browser here");
        }
        covers_.picker().searchWeb(argument);
        return done({{"browser", browserInFront()}});
    }
    case Kind::BrowserClose: {
        if (!webBrowser_ || !webBrowser_->isOpen()) {
            return refused(409, "the browser is not open");
        }
        webBrowser_->close();
        return done({{"closed", true}});
    }
    case Kind::GetFolders:
        return done(foldersJson(preferences_.values().folders));
    case Kind::ChangeFolders:
        return changeFolders(argument);
    case Kind::GetFileRequest:
        return fileRequest();
    case Kind::AnswerFileRequest:
        return answerFileRequest(argument);
    case Kind::FolderOpen: {
        if (preferences_.values().folders.find(argument) == nullptr) {
            return refused(404, "no folder " + argument);
        }
        showPlayerFolder(argument, {});
        return done({{"open", argument}, {"shelf", shell_.shelf().tiles().size()}});
    }
    case Kind::FolderPick: {
        const gpu2d::ui::Screen* top = shell_.screens().navigator().top();
        if (top == nullptr || !top->id().starts_with("folder-")) {
            return refused(409, "no folder page is on top");
        }
        const RowStep row = rowStepOf(argument).value_or(RowStep{.id = argument});
        folders_.run(row.id, row.step);
        const gpu2d::ui::Screen* now = shell_.screens().navigator().top();
        return done({{"picked", argument}, {"top", now == nullptr ? "" : now->id()}});
    }
    case Kind::ModsAdd:
        if (!mods_.isOpen()) {
            return refused(409, "no Mods page is open");
        }
        mods_.offer(argument);
        return done({{"looking at", argument}});
    case Kind::MenuPick:
        return pickFromMenu(argument);
    case Kind::TabShow: {
        const auto tab =
            std::ranges::find_if(browser_.tabs(), [&argument](const library::Tab& each) {
                return library::key(each) == argument;
            });
        if (tab == browser_.tabs().end()) {
            return refused(404, "no tab " + argument);
        }
        goToSection(library::Tab{*tab});
        return done({{"tab", argument}, {"shelf", shell_.shelf().tiles().size()}});
    }
    case Kind::IdleDelays: {
        if (!host_.idleSleep) {
            return refused(409, "openSU is not its own session here");
        }
        const json asked = json::parse(argument, nullptr, false);
        if (!asked.is_object()) {
            return refused(400, "a JSON object with \"dim\" and \"sleep\" in seconds");
        }
        host::IdleSleep::Delays delays = host_.idleSleep->delays();
        for (const auto& [key, delay] :
             {std::pair{"dim", &delays.dim}, std::pair{"sleep", &delays.sleep}}) {
            if (const auto found = asked.find(key); found != asked.end()) {
                if (!found->is_number_unsigned()) {
                    return refused(400, std::string{key} + " is whole seconds");
                }
                *delay = std::chrono::seconds{found->get<std::uint32_t>()};
            }
        }
        host_.idleSleep->setDelays(delays);
        const auto seconds = [](host::IdleSleep::Clock::duration delay) {
            return std::chrono::duration_cast<std::chrono::seconds>(delay).count();
        };
        return done({{"dim", seconds(delays.dim)}, {"sleep", seconds(delays.sleep)}});
    }
    case Kind::ScreenOff:
    case Kind::ScreenOn:
        if (!screenOff_.offered()) {
            return refused(409, "openSU does not have the screen here");
        }
        if (command.kind == Kind::ScreenOn) {
            screenOff_.turnOn(std::chrono::steady_clock::now());
        } else if (!screenOff_.turnOff(std::chrono::steady_clock::now())) {
            return refused(409, "the screen could not be turned off");
        }
        return done({{"screenOff", screenOff_.off()}});
    }
    return refused(400, "unknown probe");
}

PathCardOwner* ShellApp::fileRequestCard() {
    if (hostFiles_.active()) {
        return &hostFiles_;
    }
    return fileRequests_ && fileRequests_->shown() != nullptr && !fileRequests_->askedThere()
               ? &paths_
               : nullptr;
}

ControlAnswer ShellApp::fileRequest() {
    if (!fileRequests_ && !remotePlay_.streaming()) {
        return refused(409, "openSU does not answer programs that ask for files here");
    }
    const PathCardOwner* owner = fileRequestCard();
    json out{{"shown", owner != nullptr},
             {"stepping", hostFiles_.waits()},
             {"askedThere",
              fileRequests_ && fileRequests_->askedThere() && fileRequests_->shown() != nullptr},
             {"waiting", fileRequests_ ? fileRequests_->waiting() : 0}};
    if (owner == nullptr) {
        return done(out);
    }
    const PathCard card = owner->card();
    const auto namesOf = [](const std::vector<PathCard::Entry>& entries) {
        json names = json::array();
        for (const PathCard::Entry& entry : entries) {
            names.push_back(entry.name);
        }
        return names;
    };
    out["title"] = card.title;
    out["note"] = card.note;
    out["several"] = card.several;
    out["folder"] = card.folder;
    out["folders"] = namesOf(card.folders);
    out["files"] = namesOf(card.listed);
    out["refusal"] = card.refusal;
    out["name"] = card.name;
    out["ticked"] = card.ticked;
    out["filters"] = card.filters;
    out["filter"] = card.filter < card.filters.size() ? card.filters[card.filter] : std::string{};
    out["places"] = json::array();
    for (const PathCard::Entry& place : card.places) {
        out["places"].push_back({{"name", place.name}, {"folder", place.path}});
    }
    return done(out);
}

ControlAnswer ShellApp::answerFileRequest(const std::string& change) {
    PathCardOwner* card = fileRequestCard();
    if (card == nullptr) {
        return refused(409, "no program's request for a file is shown");
    }
    const json asked = json::parse(change, nullptr, false);
    const auto text = [&asked](const char* key) {
        const auto found = asked.find(key);
        return found != asked.end() && found->is_string() ? found->get<std::string>()
                                                          : std::string{};
    };
    if (!asked.is_object() || text("op").empty()) {
        return refused(400, "a JSON object with an \"op\"");
    }
    const std::string op = text("op");
    if (op == "enter") {
        card->enter(text("path"));
    } else if (op == "pick") {
        card->pick(text("path"));
    } else if (op == "tick") {
        card->tick(text("path"));
    } else if (op == "name") {
        card->nameIt(text("name"));
    } else if (op == "filter") {
        const std::vector<std::string> filters = card->card().filters;
        const auto named = std::ranges::find(filters, text("name"));
        if (named == filters.end()) {
            return refused(404, "the request has no filter " + text("name"));
        }
        card->filterBy(static_cast<std::size_t>(named - filters.begin()));
    } else if (op == "take") {
        card->take();
    } else if (op == "cancel") {
        card->cancel();
    } else {
        return refused(400, "no op " + op + "; enter, pick, tick, name, filter, take, cancel");
    }
    return fileRequest();
}

ControlAnswer ShellApp::changeFolders(const std::string& argument) {
    const json asked = json::parse(argument, nullptr, false);
    if (!asked.is_object() || !asked.contains("op") || !asked["op"].is_string()) {
        return refused(400, "a JSON object with an \"op\"");
    }
    const auto text = [&asked](const char* key) {
        const auto found = asked.find(key);
        return found != asked.end() && found->is_string() ? found->get<std::string>()
                                                          : std::string{};
    };
    library::PlayerFolders& folders = preferences_.values().folders;
    const std::string op = text("op");
    const std::string id = text("id");
    const std::optional<library::GameFilter> filter = library::gameFilterOf(text("rule"));
    if (!filter) {
        return refused(400, "no rule " + text("rule") +
                                "; installed, elsewhere or not-installed, favourite, tag:<id>, "
                                "source:<folder key>, joined by commas in that order");
    }
    bool changed = false;
    json answer{{"op", op}};
    if (op == "create") {
        const std::optional<std::string> made =
            folders.create(text("name"), text("parent"), *filter);
        changed = made.has_value();
        if (made) {
            answer["id"] = *made;
        }
    } else if (op == "rename") {
        changed = folders.rename(id, text("name"));
    } else if (op == "icon") {
        changed = folders.setIcon(id, text("icon"));
    } else if (op == "fill") {
        changed = folders.setFilter(id, *filter);
    } else if (op == "parent") {
        changed = folders.setParent(id, text("parent"));
    } else if (op == "delete") {
        changed = folders.remove(id);
    } else if (op == "pin" || op == "unpin") {
        changed = op == "pin" ? folders.pin(id) : folders.unpin(id);
    } else if (op == "add" || op == "take") {
        std::variant<std::string, ControlAnswer> named = probeGame(text("game"));
        if (auto* refusal = std::get_if<ControlAnswer>(&named)) {
            return *refusal;
        }
        const library::Game* game = ownGame(std::get<std::string>(named));
        const library::GameSlot slot = library::gameSlot(library_.games(), *game);
        changed = op == "add" ? folders.add(id, slot) : folders.take(id, slot);
        answer["game"] = slot.key;
    } else {
        return refused(400,
                       "no op " + op +
                           "; create, rename, icon, fill, parent, delete, pin, unpin, add, take");
    }
    if (!changed) {
        return refused(409, op + " changed nothing");
    }
    preferences_.save();
    return done(answer);
}

ControlAnswer ShellApp::pickFromMenu(const std::string& argument) {
    const std::vector<std::string> parts = steps(argument);
    if (parts.size() != 2) {
        return refused(400, "a tile, then ` > ` and an entry of its menu");
    }
    std::optional<std::string> gameId;
    if (std::variant<std::string, ControlAnswer> named = probeGame(parts.front());
        std::holds_alternative<std::string>(named)) {
        gameId = std::get<std::string>(named);
    }
    const std::vector<ui::Tile>& tiles = shell_.shelf().tiles();
    const auto tile = std::ranges::find_if(tiles, [&](const ui::Tile& candidate) {
        if (const auto* game = std::get_if<library::Game>(&candidate.item)) {
            return gameId && game->id == *gameId;
        }
        const std::optional<library::Folder> folder = library::folderOf(candidate.item);
        if (!folder) {
            return false;
        }
        const auto* own = std::get_if<library::FolderTile>(&*folder);
        return library::key(*folder) == parts.front() ||
               sameWords(library::name(*folder), parts.front()) ||
               (own != nullptr && own->id == parts.front());
    });
    if (tile == tiles.end()) {
        return refused(404, "the shelf showing has no tile " + parts.front());
    }
    closePages();
    shell_.home().focusTile(static_cast<std::size_t>(tile - tiles.begin()));
    contextMenu_.open();
    std::string entries;
    for (const ui::SettingsRow& entry : contextMenu_.entries()) {
        if (entry.id == parts.back() || sameWords(entry.label, parts.back())) {
            const std::string picked = entry.id;
            contextMenu_.run(picked, 0);
            const gpu2d::ui::Screen* top = shell_.screens().navigator().top();
            return done({{"picked", picked}, {"top", top == nullptr ? "" : top->id()}});
        }
        entries += (entries.empty() ? "" : ", ") + entry.label;
    }
    contextMenu_.close();
    return refused(404, "its menu has no " + parts.back() + "; its entries: " + entries);
}

} // namespace opensu::app
