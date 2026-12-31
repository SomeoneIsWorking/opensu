#include "details_controller.hpp"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "details_screen.hpp"
#include "library/emulator_choice.hpp"
#include "library/game_builds.hpp"
#include "library/launch_options.hpp"
#include "library/linked_play.hpp"
#include "library/rom_systems.hpp"
#include "library/titles.hpp"
#include "library/wine.hpp"
#include "lucent/text.h"
#include "retro/save_paths.hpp"
#include "retro_launch.hpp"
#include "settings/video_settings.hpp"
#include "shader_preset_tree.hpp"
#include "ui/moment_text.hpp"

namespace opensu::app {
namespace {

inline constexpr std::size_t changedNamed = 3;

/// "Same as every game", "2 changed: Shader, Button mapping", "5 changed: a, b and 3 more".
std::string changedText(const std::vector<std::string>& changed) {
    if (changed.empty()) {
        return "Same as every game";
    }
    const std::size_t named = changed.size() <= changedNamed ? changed.size() : changedNamed - 1;
    std::string text = std::to_string(changed.size()) + " changed: ";
    for (std::size_t i = 0; i < named; ++i) {
        text += (i == 0 ? "" : ", ") + changed[i];
    }
    if (named < changed.size()) {
        text += " and " + std::to_string(changed.size() - named) + " more";
    }
    return text;
}

std::string emulatorSourceText(library::EmulatorSource source, const library::Game& game) {
    switch (source) {
    case library::EmulatorSource::Game:
        return "Set for this game";
    case library::EmulatorSource::Romset:
        return "Automatic (romset)";
    case library::EmulatorSource::System:
        return "From " + library::roms::systemLabel(game.sourceId);
    case library::EmulatorSource::Search:
        break;
    }
    return "Automatic";
}

/// Game settings' own rows with the ports' options `rows` before them.
std::vector<ui::SettingsCategory> everyRow(std::vector<ui::SettingsCategory> rows,
                                           ui::GameDetails details) {
    std::ranges::move(details.settingsRows, std::back_inserter(rows));
    std::ranges::move(details.libraryRows, std::back_inserter(rows));
    return rows;
}

} // namespace

const gpu2d::ui::Screen* DetailsController::page() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const DetailsScreen*>(screen) != nullptr;
    });
    return found == open.end() ? nullptr : *found;
}

bool DetailsController::isOpen() const {
    return page() != nullptr;
}

const ui::GameDetails* DetailsController::details() const {
    return isOpen() && details_ ? &*details_ : nullptr;
}

bool DetailsController::hasRow(std::string_view id) const {
    const ui::GameDetails* shown = details();
    if (shown == nullptr) {
        return false;
    }
    const auto among = [id](const std::vector<ui::SettingsRow>& rows) {
        return std::ranges::any_of(rows, [id](const ui::SettingsRow& row) {
            return ui::copyRowOf(row.id).id == id;
        });
    };
    return id == ui::detailsLaunchId || id == shown->launch.rowId || among(shown->actions) ||
           among(shown->more) || among(shown->ports) || among(portRows_) ||
           std::ranges::any_of(everyRow(portRows(shown_), *shown),
                               [&among](const ui::SettingsCategory& category) {
                                   return among(category.rows);
                               });
}

ui::GameSettingsView DetailsController::jobsOf(const library::Game& game) const {
    ui::GameSettingsView view;
    view.suspended = hooks_.suspended(game);
    view.installing = hooks_.installing(game);
    view.transfer = hooks_.transfer(game);
    view.updating = hooks_.updating(game);
    view.verifying = hooks_.verifying(game);
    return view;
}

ui::GameSettingsView DetailsController::settingsOf(const library::Game& game) const {
    ui::GameSettingsView view = jobsOf(game);
    view.appEntry = hooks_.appEntry(game);
    view.workshop = hooks_.hasWorkshop(game);
    view.mods = hooks_.hasMods(game);
    view.achievements = hooks_.achievements(game);
    const settings::SettingLayers& layers = gameSettings_.layers();
    view.launchOptions = library::launchOptionsOf(layers, game);
    if (const library::StartRoute* kept = library::routeKept(layers, game)) {
        view.startsBy = static_cast<std::size_t>(kept - game.routes.data());
    }
    if (!game.emulatorOptions.empty()) {
        view.emulatorSource = emulatorSourceText(library::pickFor(layers, game).source, game);
    }
    const library::roms::EmulatorCatalog& catalog = downloads_.setup().catalog;
    const settings::LayerKeys keys = library::layerKeysOf(game);
    if (builtInOf(game, catalog) != nullptr) {
        const settings::Resolved shader = settings::resolveShader(layers, keys);
        for (const settings::ChoiceKey& video : settings::videoKeys) {
            const settings::Resolved resolved =
                layers.resolve(keys, video.key, std::string{video.choices[0].key});
            if (resolved.from) {
                view.facts.push_back(
                    ui::detailsFact(std::string{video.label},
                                    std::string{settings::choiceLabel(video, resolved.value)} +
                                        " · " + sourceText(resolved.from, catalog)));
            }
        }
        if (shader.from) {
            view.facts.push_back(ui::detailsFact(std::string{settings::shaderLabel},
                                                 presetLabel(shader.value) + " · " +
                                                     sourceText(shader.from, catalog)));
        }
    }
    if (const std::optional<std::vector<std::string>> changed = hooks_.gameSettings(game)) {
        view.gameSettings = changedText(*changed);
    }
    if (const std::optional<retro::ResumeHeader> kept =
            game.source == library::Source::Rom ? hooks_.resume(game) : std::nullopt) {
        const library::roms::EmulatorEntry* runner = builtInOf(game, catalog);
        view.resume = runner != nullptr && retro::coreName(runner->core) == kept->core
                          ? "Resumes from " + ui::momentText(kept->saved)
                          : "Kept by " + (kept->coreLabel.empty() ? kept->core : kept->coreLabel) +
                                ", which " + game.title + " does not start on";
    }
    if (library::linkable(game)) {
        view.linked = true;
        view.partners = hooks_.partners();
    }
    view.online = library::netplayable(game) || (game.installed && game.onlinePlayers > 1);
    view.copySaves = hooks_.copySavesOffer(game);
    const SharedSaves::View shared = hooks_.sharedSaves(game);
    view.sharedSaves = shared.fact;
    view.syncSaves = shared.action;
    return view;
}

std::string DetailsController::downloadOf(const library::Game& game) const {
    const std::optional<EmulatorDownloads::Progress> progress = downloads_.progress();
    if (const library::EmulatorOption* missing = ui::emulatorToDownload(game);
        missing != nullptr && progress && progress->id == missing->id) {
        const std::optional<int> percent = progress->percent();
        return percent ? std::to_string(*percent) + "% · A cancels" : "Starting · A cancels";
    }
    return {};
}

DetailsController::Shown DetailsController::shownOf(const library::Game& game) const {
    return {.game = game, .copies = copiesOf(game)};
}

ui::GameDetails DetailsController::detailsOf(const Shown& shown) const {
    const library::Game& game = shown.game;
    const library::wine::OwnPrefixes& own = preferences_.values().ownWinePrefixes;
    std::vector<ui::CopyPart> copies;
    ui::GameMarks marks{.hidden = preferences_.values().hidden.contains(game),
                        .onHome = hooks_.onHome(game),
                        .elsewhere = hooks_.elsewhere(game),
                        .needsSteamHere = hooks_.needsSteamHere(game)};
    const auto copying = [&marks, this](const library::Game& copy) {
        if (std::optional<std::string> state = hooks_.copyState(copy)) {
            marks.copying.emplace(copy.id, std::move(*state));
        }
        if (std::optional<std::string> state = hooks_.fromHostState(copy)) {
            marks.fromHost.emplace(copy.id, std::move(*state));
        }
    };
    copying(game);
    std::set<std::string> seen;
    for (const library::Game& copy : shown.copies) {
        copying(copy);
        // What is the game's own, its saves and achievements say, shows once for its two builds.
        const bool first = seen.insert(copy.id).second;
        copies.push_back(
            ui::CopyPart{copy, own.contains(copy.id), first ? settingsOf(copy) : jobsOf(copy)});
    }
    return ui::detailsOf(game, marks, std::chrono::system_clock::now(), downloadOf(game),
                         own.contains(game.id), settingsOf(game), copies);
}

void DetailsController::open() {
    const library::Game* game = hooks_.focused();
    if (game == nullptr) {
        return;
    }
    if (const gpu2d::ui::Screen* shown = page()) {
        navigator_.closeFrom(*shown);
    }
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    hooks_.readAppEntries();
    openOrder_.clear();
    for (const library::Game& copy : hooks_.copies(*game)) {
        hooks_.readSaves(copy);
        openOrder_.push_back(library::buildKey(copy));
    }
    if (openOrder_.empty()) {
        hooks_.readSaves(*game);
    }
    show(*game);
    navigator_.push(std::make_unique<DetailsScreen>(*this, chrome_, images_));
}

void DetailsController::close() {
    const gpu2d::ui::Screen* shown = page();
    if (shown == nullptr) {
        return;
    }
    // input-sound.md 3.4 Close: the player dismisses a panel.
    sounds_.play(audio::Effect::Close);
    navigator_.closeFrom(*shown);
}

bool DetailsController::artDownloading() const {
    const ui::GameDetails* shown = details();
    return shown != nullptr && hooks_.artDownloading(shown->gameId);
}

bool DetailsController::headed() const {
    const ui::GameDetails* shown = details();
    return shown != nullptr && !shown->wide.empty() && preferences_.values().heroPages;
}

const ui::GameDetails& DetailsController::show(const library::Game& game) {
    shown_ = shownOf(game);
    ui::GameDetails next = detailsOf(shown_);
    follows_.built();
    if (!details_ || *details_ != next) {
        details_ = std::move(next);
        ++revision_;
    }
    return *details_;
}

void DetailsController::service() {
    if (follows_.stale()) {
        refresh();
    }
}

void DetailsController::refresh() {
    if (!isOpen() || !details_) {
        return;
    }
    const std::optional<library::Game> game = hooks_.find(details_->gameId);
    if (!game) {
        navigator_.closeFrom(*page());
        return;
    }
    const bool downloading = ui::actionOf(*details_, ui::detailsDownloadId) != nullptr;
    const ui::GameDetails& shown = show(*game);
    // The emulator arrived: Play is what the player came for.
    if (downloading && ui::actionOf(shown, ui::detailsDownloadId) == nullptr &&
        navigator_.top() == page() && navigator_.focused() == ui::detailsDownloadId) {
        navigator_.focus(ui::detailsLaunchId);
    }
}

std::optional<library::Game> DetailsController::current() {
    if (!details_) {
        return std::nullopt;
    }
    std::optional<library::Game> game = hooks_.find(details_->gameId);
    if (!game) {
        close();
    }
    return game;
}

std::vector<library::Game> DetailsController::copiesOf(const library::Game& game) const {
    std::vector<library::Game> copies = hooks_.copies(game);
    std::ranges::stable_sort(copies, {}, [this](const library::Game& copy) {
        return std::ranges::find(openOrder_, library::buildKey(copy)) - openOrder_.begin();
    });
    return copies;
}

std::optional<library::Game> DetailsController::rowGame(const std::string& gameId) const {
    if (!details_) {
        // The Game settings panel over a running game names its game in each row; the grid behind
        // it may show another page.
        const std::optional<library::Game> game =
            gameId.empty() ? std::nullopt : hooks_.owned(library::gameOfKey(gameId));
        return game ? std::optional{library::buildNamed(*game, gameId)} : game;
    }
    std::optional<library::Game> game = hooks_.find(details_->gameId);
    if (!game || gameId.empty()) {
        return game;
    }
    const std::vector<library::Game> copies = hooks_.copies(*game);
    const auto copy = std::ranges::find(copies, gameId, library::buildKey);
    if (copy != copies.end()) {
        return *copy;
    }
    if (gameId == game->id) {
        return game;
    }
    game = hooks_.find(library::gameOfKey(gameId));
    return game ? std::optional{library::buildNamed(*game, gameId)} : game;
}

std::vector<ui::SettingsCategory>
DetailsController::settingsRowsOf(const library::Game& game) const {
    std::vector<ui::SettingsCategory> rows = portRows(shownOf(game));
    std::ranges::move(detailsOf(shownOf(game)).settingsRows, std::back_inserter(rows));
    return rows;
}

std::vector<ui::SettingsCategory> DetailsController::portRows(const Shown& shown) const {
    std::vector<ui::SettingsCategory> rows;
    const std::vector<library::Game> alone{shown.game};
    for (const library::Game& game : shown.copies.empty() ? alone : shown.copies) {
        if (std::optional<ui::SettingsCategory> options = ports_.rowsOf(game)) {
            rows.push_back(std::move(*options));
        }
    }
    return rows;
}

std::vector<ui::SettingsCategory>
DetailsController::everySettingsRowOf(const library::Game& game) const {
    const Shown shown = shownOf(game);
    return everyRow(portRows(shown), detailsOf(shown));
}

void DetailsController::launch(const std::string& id) {
    if (const std::optional<library::Game> game = rowGame(id)) {
        start(*game);
    }
}

void DetailsController::start(const library::Game& game) {
    hooks_.launch(game);
}

void DetailsController::run(const std::string& rowId, int step) {
    const auto [id, gameId] = ui::copyRowOf(rowId);
    if (id == ui::detailsBackId) {
        close();
        return;
    }
    const std::optional<library::Game> game = rowGame(gameId);
    if (!game) {
        return;
    }
    if (PortSession::owns(id)) {
        ports_.step(*game, id, step);
    } else if (id == ui::detailsLaunchId || id == ui::detailsInstallId) {
        start(*game);
    } else if (id == ui::detailsJoinId) {
        hooks_.sit(*game, RemoteSeat::Beside);
    } else if (id == ui::detailsContinueId) {
        hooks_.sit(*game, hooks_.continues(*game) ? RemoteSeat::Own : RemoteSeat::TakeOver);
    } else if (id == ui::detailsCloseId) {
        hooks_.askToClose(*game);
    } else if (id == ui::detailsUpdateId) {
        update_.request(*game);
    } else if (id == ui::detailsDefaultId) {
        hooks_.makeDefault(*game);
        // The player's own choice re-orders the page at once.
        openOrder_.clear();
        for (const library::Game& copy : hooks_.copies(*game)) {
            openOrder_.push_back(library::buildKey(copy));
        }
        refresh();
        showPlay();
    } else if (id == ui::detailsCopyHereId) {
        hooks_.copyHere(*game);
    } else if (id == ui::detailsPlayFromHostId) {
        hooks_.playFromHost(*game);
    } else if (id == ui::detailsInstallHereId) {
        hooks_.signInToSteam();
    } else if (id.starts_with(ui::detailsInstallOnPrefix)) {
        hooks_.installOn(*game, id.substr(ui::detailsInstallOnPrefix.size()));
    } else if (id == ui::detailsDownloadId) {
        downloadEmulator(*game);
    } else if (id == ui::detailsWinePrefixId) {
        toggleOwnPrefix(*game);
    } else if (id == ui::detailsRunsThroughId) {
        toggleRunsThrough(*game);
    } else if (id == ui::detailsStartsById) {
        stepStartsBy(*game, step);
    } else if (id == ui::detailsHomeId) {
        // Off Home, the page closes with the tile it was opened over (`service`).
        hooks_.setOnHome(*game, !hooks_.onHome(*game));
    } else if (id == ui::detailsHiddenId) {
        hooks_.setHidden(*game, !preferences_.values().hidden.contains(*game));
        // The game leaves or joins the shelf the page was opened over.
        close();
    } else if (id == ui::detailsVerifyId) {
        update_.verify(*game);
    } else if (id == ui::detailsAppEntryId) {
        hooks_.chooseAppEntry(*game);
    } else if (id == ui::detailsUninstallId) {
        uninstall(*game);
    } else if (id == ui::detailsRenameId) {
        hooks_.rename(*game);
    } else if (id == ui::detailsChangeFileId) {
        hooks_.changeFile(*game);
    } else if (id == ui::detailsRemoveId) {
        hooks_.remove(*game);
    } else if (id == ui::detailsSyncSavesId) {
        hooks_.syncSaves(*game);
    } else if (id == ui::detailsLinkedId) {
        if (const std::optional<library::Game> linked = library::splitScreenGame(*game)) {
            hooks_.launch(*linked);
        }
    } else if (id.starts_with(ui::detailsPlayWithPrefix)) {
        hooks_.playWith(*game, id.substr(ui::detailsPlayWithPrefix.size()));
    } else if (id == ui::detailsPlayOnlineId) {
        hooks_.playOnline(*game);
    } else if (id.starts_with(ui::detailsPortPickPrefix)) {
        pickPortOf(*game, std::stoul(id.substr(ui::detailsPortPickPrefix.size())));
    } else if (id == ui::detailsStartFreshId) {
        if (const std::string refused = hooks_.startFresh(*game); !refused.empty()) {
            hooks_.say(refused, true);
            // No owner watches the state's file, which may have changed.
            refresh();
            return;
        }
        hooks_.launch(*game);
    }
}

void DetailsController::setLevel(const std::string& rowId, int level) {
    const auto [id, gameId] = ui::copyRowOf(rowId);
    if (const std::optional<library::Game> game = rowGame(gameId)) {
        ports_.setLevel(*game, id, level);
    }
}

void DetailsController::openPage(const std::string& rowId) {
    const auto [id, gameId] = ui::copyRowOf(rowId);
    const std::optional<library::Game> game = rowGame(gameId);
    if (!game) {
        return;
    }
    if (id == ui::detailsMoreId) {
        // input-sound.md 3.4 Open: a panel appears.
        sounds_.play(audio::Effect::Open);
        navigator_.push(std::make_unique<DetailsListScreen>(
            *this, chrome_, images_, std::string{ui::detailsMoreId}, "More", [this] {
                return details_ ? details_->more : std::vector<ui::SettingsRow>{};
            }));
    } else if (id == ui::detailsPortsId) {
        sounds_.play(audio::Effect::Open);
        navigator_.push(std::make_unique<DetailsListScreen>(
            *this, chrome_, images_, std::string{ui::detailsPortsId}, "Fan ports", [this] {
                return details_ ? details_->ports : std::vector<ui::SettingsRow>{};
            }));
    } else if (id == ui::detailsPortOfId) {
        askPortOf(*game);
    } else if (id == ui::detailsSettingsId || id == ui::detailsEmulatorId) {
        hooks_.openGameSettings(*game, [this] {
            return details_ ? everyRow(portRows(shown_), *details_)
                            : std::vector<ui::SettingsCategory>{};
        });
    } else if (id == ui::detailsArtworkId) {
        hooks_.chooseArtwork(*game);
    } else if (id == ui::detailsLaunchOptionsId) {
        hooks_.launchOptions(*game);
    } else if (id == ui::detailsControlsId) {
        hooks_.controls(*game);
    } else if (id == ui::detailsMatchId) {
        hooks_.matchGame(*game);
    } else if (id == ui::detailsSavesId) {
        hooks_.copySaves(*game);
    } else if (id == ui::detailsWorkshopId) {
        hooks_.openWorkshop(*game);
    } else if (id == ui::detailsModsId) {
        hooks_.openMods(*game);
    } else if (id == ui::detailsAchievementsId) {
        hooks_.openAchievements(*game);
    }
}

void DetailsController::askPortOf(const library::Game& game) {
    portRows_.clear();
    const auto add = [this, &game](std::string label, bool now) {
        const std::string pick =
            std::string{ui::detailsPortPickPrefix} + std::to_string(portRows_.size());
        ui::SettingsRow row = ui::makeRow(ui::copyRowId(game.id, pick), ui::RowKind::Action,
                                          std::move(label), {}, {});
        row.here = now;
        portRows_.push_back(std::move(row));
    };
    add("No other game", game.versionOf.empty());
    for (std::string& title : hooks_.portCandidates(game)) {
        const bool now = library::titleKey(title) == library::titleKey(game.versionOf);
        add(std::move(title), now);
    }
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<DetailsListScreen>(
        *this, chrome_, images_, std::string{ui::detailsPortOfId}, "Port of which game?", [this] {
            return details_ ? portRows_ : std::vector<ui::SettingsRow>{};
        }));
}

void DetailsController::pickPortOf(const library::Game& game, std::size_t place) {
    if (place >= portRows_.size()) {
        return;
    }
    const std::string title = place == 0 ? std::string{} : portRows_[place].label;
    // The page's tile may be another version's now.
    close();
    hooks_.joinGame(game, title);
    hooks_.say(title.empty() ? game.title + " is a game of its own now"
                             : game.title + " is now a way to play " + title,
               false);
}

void DetailsController::showPlay() {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto shown = std::ranges::find(open, page());
    if (shown == open.end()) {
        return;
    }
    if (std::next(shown) != open.end()) {
        navigator_.closeFrom(**std::next(shown));
    }
    navigator_.focus(ui::detailsLaunchId);
}

void DetailsController::downloadEmulator(const library::Game& game) {
    const library::EmulatorOption* missing = ui::emulatorToDownload(game);
    if (missing == nullptr) {
        return;
    }
    if (const std::optional<EmulatorDownloads::Progress> progress = downloads_.progress();
        progress && progress->id == missing->id) {
        downloads_.cancel(missing->id);
    } else if (const std::string refused = downloads_.start(missing->id); !refused.empty()) {
        hooks_.say(refused, true);
    }
}

void DetailsController::toggleOwnPrefix(const library::Game& game) {
    library::wine::OwnPrefixes& own = preferences_.values().ownWinePrefixes;
    const bool nowOwn = !own.contains(game.id);
    own.set(game.id, nowOwn);
    preferences_.save();
    hooks_.say(game.title + (nowOwn ? " gets a Wine prefix of its own."
                                    : " shares the Wine prefix again, and its own is kept."),
               false);
}

void DetailsController::toggleRunsThrough(const library::Game& game) {
    std::set<std::string>& picked = preferences_.values().throughFumarole;
    const bool fumarole = !game.fromFumarole;
    if (fumarole) {
        picked.insert(game.id);
    } else {
        picked.erase(game.id);
    }
    preferences_.save();
    hooks_.steamCopiesPicked();
    hooks_.say(game.title + " runs through " + (fumarole ? "fumarole" : "Steam") +
                   " now, with the saves of that copy.",
               false);
}

void DetailsController::stepStartsBy(const library::Game& game, int step) {
    settings::SettingLayers& layers = gameSettings_.layers();
    const library::StartRoute* kept = library::routeKept(layers, game);
    const auto ways = static_cast<std::ptrdiff_t>(game.routes.size()) + 1;
    const std::ptrdiff_t now = kept == nullptr ? 0 : kept - game.routes.data() + 1;
    const std::ptrdiff_t next = ((now + step) % ways + ways) % ways;
    library::keepRoute(layers, game,
                       next == 0 ? nullptr : &game.routes[static_cast<std::size_t>(next - 1)]);
    gameSettings_.save();
}

void DetailsController::uninstall(const library::Game& game) {
    const std::optional<std::string> what = uninstall_.removal(game);
    if (!what) {
        return;
    }
    navigator_.push(gpu2d::ui::confirm(
        UninstallPrompt::question(game), *what, "Uninstall", [this, id = library::buildKey(game)] {
            if (const std::optional<library::Game> gone = rowGame(id)) {
                uninstall_.start(*gone);
            }
        }));
}

} // namespace opensu::app
