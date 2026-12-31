#include "game_details.hpp"

#include <algorithm>
#include <cstddef>
#include <ctime>
#include <iterator>
#include <numeric>
#include <set>
#include <span>
#include <utility>

#include "clock/local_time.hpp"
#include "library/game_builds.hpp"
#include "library/launch_options.hpp"
#include "library/match_pick.hpp"
#include "library/own_games.hpp"
#include "library/rom_systems.hpp"
#include "library/titles.hpp"
#include "library/wine.hpp"
#include "lucent/text.h"
#include "message_text.hpp"
#include "settings/setting_schema.hpp"
#include "version_names.hpp"

namespace opensu::ui {
namespace {

constexpr long long monthSeconds = 86400LL * 31;

std::string ago(long long count, const char* unit) {
    return lucent::text::counted(static_cast<std::size_t>(count), unit) + " ago";
}

} // namespace

std::string launchVerb(const library::Game& game) {
    if (game.source == library::Source::Remote) {
        return !library::runsOnItsHost(game) ? "Play on " + game.hostName
               : game.seats.suspended        ? "Resume on " + game.hostName
                                             : "Join or continue";
    }
    return game.installed ? "Play" : "Install";
}

std::string badgeOf(const library::Game& game) {
    if (game.source == library::Source::Rom) {
        if (const library::roms::RomSystem* system = library::roms::systemByKey(game.sourceId)) {
            return std::string{system->label};
        }
    }
    if (game.source == library::Source::Remote) {
        return "On " + game.hostName + (game.hostOnline ? "" : " · offline");
    }
    return std::string{library::label(game.source)};
}

std::string minutesText(int minutes) {
    if (minutes >= 60) {
        return std::to_string(minutes / 60) + " h " + std::to_string(minutes % 60) + " min";
    }
    return std::to_string(minutes) + " min";
}

namespace {

/// The ROM's emulator as a fact: its name and whether it is installed, or what to install.
std::string emulatorText(const library::Game& game) {
    if (game.emulatorOptions.empty()) {
        return "none known for this system";
    }
    const library::EmulatorOption* chosen = library::runningEmulator(game);
    if (chosen == nullptr) {
        if (std::ranges::any_of(game.emulatorOptions, [](const library::EmulatorOption& option) {
                return option.romset == library::RomsetFit::Pending;
            })) {
            return "picked once the romset is checked";
        }
        if (!game.romset.empty()) {
            return "none for this romset";
        }
        if (const library::EmulatorOption* missing = emulatorToDownload(game)) {
            return missing->name + " · downloads when you press Play";
        }
        return game.unavailable.empty() ? "none installed" : game.unavailable;
    }
    std::string text = chosen->name + (chosen->installed ? " · installed" : " · not installed");
    if (chosen->romset == library::RomsetFit::Matches) {
        text += " · romset matches";
    } else if (chosen->romset == library::RomsetFit::Mismatch) {
        text += " · romset does not match";
    }
    return text;
}

SettingsRow action(std::string_view id, std::string label, std::string value = {}) {
    return makeRow(std::string{id}, RowKind::Action, std::move(label), {}, std::move(value));
}

} // namespace

std::string lastPlayedText(const std::optional<std::chrono::system_clock::time_point>& at,
                           std::chrono::system_clock::time_point now) {
    if (!at) {
        return "Never played";
    }
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(now - *at).count();
    if (seconds < 60) {
        return "Just now";
    }
    if (seconds < 3600) {
        return ago(seconds / 60, "minute");
    }
    if (seconds < 86400) {
        return ago(seconds / 3600, "hour");
    }
    if (seconds < monthSeconds) {
        return ago(seconds / 86400, "day");
    }
    const std::time_t when = std::chrono::system_clock::to_time_t(*at);
    const std::tm parts = clock::localTime(when);
    std::string date(16, '\0');
    date.resize(std::strftime(date.data(), date.size(), "%Y-%m-%d", &parts));
    return date;
}

const library::EmulatorOption* emulatorToDownload(const library::Game& game) {
    if (game.source != library::Source::Rom || !game.launch.empty()) {
        return nullptr;
    }
    const auto missing = [](const library::EmulatorOption& option) {
        return !option.installed && option.downloadable && option.problem.empty();
    };
    const auto& options = game.emulatorOptions;
    if (const library::EmulatorOption* chosen = library::runningEmulator(game)) {
        return missing(*chosen) ? chosen : nullptr;
    }
    // Unpicked, a core the romset does not match, or is not checked against yet, is not offered.
    const auto first = std::ranges::find_if(options, [&missing](const auto& option) {
        return missing(option) && option.romset != library::RomsetFit::Mismatch &&
               option.romset != library::RomsetFit::Pending;
    });
    return first == options.end() ? nullptr : &*first;
}

SettingsRow detailsFact(std::string label, std::string value) {
    std::string id = "fact/" + label;
    return makeRow(std::move(id), RowKind::Info, std::move(label), {}, std::move(value));
}

namespace {

/// A game on the page, whose rows say which copy they act on when the page has several.
struct PageCopy {
    const library::Game& game;
    const GameSettingsView& settings;
    bool ownWinePrefix;
    bool named;
    /// What it is called beside the page's other copies.
    std::string store;
    /// Whether it is the page's first version of its game: the other build shows none of what
    /// belongs to the game itself.
    bool first{true};

    /// `row` as this copy's row on the page.
    [[nodiscard]] SettingsRow asNamed(SettingsRow row) const {
        if (named) {
            row.id = copyRowId(library::buildKey(game), row.id);
            row.label += " (" + store + ")";
        }
        return row;
    }
};

/// A game the player added themselves, which they can rename and remove.
bool ownedOutright(const library::Game& game) {
    return game.source == library::Source::Own && !game.fromGameFolder;
}

LaunchButton launchOf(const PageCopy& copy) {
    const library::Game& game = copy.game;
    if (game.source == library::Source::Remote) {
        return LaunchButton{versionPlayLabel(game, copy.store), library::buildKey(game),
                            library::playsStreamed(game), runnerMark(game)};
    }
    const std::optional<std::string>& installing = copy.settings.installing;
    const std::string verb = copy.settings.suspended              ? std::string{"Resume"}
                             : !copy.game.installed && installing ? std::string{"Installing"}
                                                                  : launchVerb(game);
    std::string label = copy.named ? versionVerb(verb, game, copy.store) : verb;
    if (!copy.game.installed && installing && !installing->empty()) {
        label += " · " + *installing;
    }
    return LaunchButton{std::move(label), library::buildKey(game), library::playsStreamed(game),
                        runnerMark(game)};
}

/// Whether another openSU runs `game` now and it can be played from here.
bool runsWithinReach(const library::Game& game) {
    return library::runsOnItsHost(game) && playsNow(game);
}

/// "Running on Desk, played there and on Deck"; "Running on Desk" from one that does not say
/// where, or when it is played there alone; "Suspended on Desk".
std::string runningText(const library::Game& game) {
    if (game.seats.suspended) {
        return "Suspended on " + game.hostName;
    }
    std::vector<std::string> places;
    places.reserve(game.seats.on.size() + 2);
    for (const std::string& device : game.seats.on) {
        places.push_back("on " + device);
    }
    if (game.seats.here) {
        places.emplace_back("on this device");
    }
    if (!places.empty() && game.seats.there) {
        places.insert(places.begin(), "there");
    }
    return "Running on " + game.hostName + (places.empty() ? "" : ", played " + inOneRow(places));
}

/// The ways into a game its openSU runs now, best first; each names that openSU where `several`
/// run it.
std::vector<SettingsRow> seatRows(const library::Game& game, bool several) {
    std::vector<SettingsRow> rows;
    if (game.seats.here || game.seats.suspended) {
        rows.push_back(action(detailsLaunchId, "Resume"));
        if (game.seats.suspended) {
            rows.push_back(withIcon(action(detailsCloseId, "Close game"), Icon::Close));
        }
    } else {
        if (!game.seats.full) {
            rows.push_back(action(detailsJoinId, "Join"));
        }
        rows.push_back(action(detailsContinueId, "Continue here"));
        rows.back().note = "Moves the game to this device";
    }
    for (SettingsRow& row : rows) {
        row.id = copyRowId(game.id, row.id);
        row.streams = true;
        row.runner = runnerMark(game);
        if (several) {
            row.label += " (" + game.hostName + ")";
        }
        if (!game.unavailable.empty()) {
            row.note = game.unavailable;
        }
    }
    return rows;
}

std::vector<SettingsRow> factsOf(const library::Game& game, const GameMarks& marks,
                                 std::chrono::system_clock::time_point now,
                                 const GameSettingsView& settings) {
    const bool rom = game.source == library::Source::Rom;
    const bool own = game.source == library::Source::Own;
    const bool updatable = game.installed && game.updateAvailable && !rom;
    std::vector<SettingsRow> facts;
    facts.push_back(detailsFact("Status", library::installText(game) +
                                              (updatable ? ", update available" : "") +
                                              (marks.hidden ? ", hidden" : "")));
    if (!settings.transfer.empty()) {
        facts.push_back(detailsFact("Downloaded", settings.transfer));
    }
    facts.push_back(detailsFact("Last played", lastPlayedText(game.lastPlayed, now)));
    if (game.playtimeMinutes > 0) {
        facts.push_back(detailsFact("Play time", minutesText(game.playtimeMinutes)));
    }
    if (own) {
        if (!game.file.empty()) {
            facts.push_back(detailsFact("File", game.file.string()));
        }
        facts.push_back(
            detailsFact("Steam app", game.artworkKey.empty() ? "None matched" : game.artworkKey));
    }
    if (rom) {
        facts.push_back(
            detailsFact("Emulator", emulatorText(game) + (settings.emulatorSource.empty()
                                                              ? std::string{}
                                                              : " · " + settings.emulatorSource)));
        facts.insert(facts.end(), settings.facts.begin(), settings.facts.end());
        if (!game.romset.empty()) {
            facts.push_back(detailsFact("Romset", game.romset));
        }
        if (!game.romsetNearest.empty()) {
            facts.push_back(detailsFact("Nearest", game.romsetNearest));
        }
    }
    if (!settings.sharedSaves.empty()) {
        facts.push_back(detailsFact("Saves", settings.sharedSaves));
    }
    if (!settings.resume.empty()) {
        facts.push_back(detailsFact("Resume", settings.resume));
    }
    return facts;
}

/// The facts of the version Play starts, then the other versions by name.
std::vector<SettingsRow> factsOf(const PageCopy& top, std::span<const PageCopy> others,
                                 const GameMarks& marks,
                                 std::chrono::system_clock::time_point now) {
    std::vector<SettingsRow> facts = factsOf(top.game, marks, now, top.settings);
    if (others.empty()) {
        return facts;
    }
    std::string names;
    for (const PageCopy& copy : others) {
        names += (names.empty() ? "" : ", ") + copy.store;
    }
    facts.push_back(detailsFact("Other versions", names));
    return facts;
}

/// Play from <host> and Copy to this device on a paired host's game this device can take so, while
/// no copy is here.
std::vector<SettingsRow> hereRows(const library::Game& game, std::span<const PageCopy> page,
                                  const GameMarks& marks) {
    const bool here = std::ranges::any_of(page, [](const PageCopy& copy) {
        return copy.game.source != library::Source::Remote && copy.game.installed;
    });
    std::vector<SettingsRow> rows;
    if (here) {
        return rows;
    }
    if (const auto state = marks.fromHost.find(game.id); state != marks.fromHost.end()) {
        rows.push_back(
            withIcon(action(detailsPlayFromHostId, "Play from " + game.hostName, state->second),
                     Icon::QuickPlay));
    }
    if (const auto state = marks.copying.find(game.id); state != marks.copying.end()) {
        rows.push_back(withIcon(action(detailsCopyHereId, "Copy to this device", state->second),
                                Icon::Downloads));
    }
    return rows;
}

std::vector<SettingsRow> updateRows(const library::Game& game,
                                    const std::optional<std::string>& updating) {
    if (game.installed && updating) {
        // Pressed, it shows the update in Downloads.
        return {withIcon(action(detailsUpdateId, updating->empty() ? std::string{"Updating"}
                                                                   : "Updating · " + *updating),
                         Icon::Downloads)};
    }
    if (game.installed && game.updateAvailable && game.source.info().installs) {
        return {withIcon(action(detailsUpdateId, "Update"), Icon::Downloads)};
    }
    return {};
}

/// The install of a copy whose Install is on More, while it runs. Pressed, it shows it in
/// Downloads.
std::vector<SettingsRow> installingRows(const PageCopy& copy) {
    const std::optional<std::string>& installing = copy.settings.installing;
    if (copy.game.installed || !installing) {
        return {};
    }
    return {withIcon(action(detailsInstallId, "Installing", *installing), Icon::Downloads)};
}

/// The other ways to play it.
std::vector<SettingsRow> playRows(const PageCopy& copy) {
    const GameSettingsView& settings = copy.settings;
    std::vector<SettingsRow> rows;
    if (!settings.resume.empty() && copy.game.installed) {
        SettingsRow fresh = withIcon(action(detailsStartFreshId, "Start fresh"), Icon::Reset);
        fresh.confirm =
            "The game starts from the beginning, and where Save and close left it is lost.";
        fresh.confirmVerb = "Start";
        rows.push_back(std::move(fresh));
    }
    if (settings.linked) {
        rows.push_back(withIcon(action(detailsLinkedId, "Play linked (2 players)"), Icon::People));
    }
    for (const GameSettingsView::Partner& partner : settings.partners) {
        rows.push_back(withIcon(
            action(std::string{detailsPlayWithPrefix} + partner.id, "Play with " + partner.name),
            Icon::PersonPlus));
    }
    if (settings.online) {
        rows.push_back(withIcon(action(detailsPlayOnlineId, "Play online"), Icon::Globe));
    }
    return rows;
}

/// How a copy runs: its Wine prefix and launch options, on its Game settings page.
std::vector<SettingsRow> runRows(const PageCopy& copy) {
    const library::Game& game = copy.game;
    std::vector<SettingsRow> rows;
    if (game.steamAndFumarole) {
        rows.push_back(makeChoice(std::string{detailsRunsThroughId}, "Runs through",
                                  "Both have this game installed, each with saves of its own.",
                                  Options{{"Steam", "fumarole"}, game.fromFumarole ? 1U : 0U}));
    }
    if (library::wine::picksPrefix(game)) {
        rows.push_back(makeChoice(std::string{detailsWinePrefixId}, "Wine prefix", {},
                                  Options{{std::string{sharedPrefix}, std::string{ownPrefix}},
                                          copy.ownWinePrefix ? 1U : 0U}));
    }
    if (copy.first && !game.routes.empty()) {
        Options ways{{"Ask when starting"}, 0};
        for (const library::StartRoute& route : game.routes) {
            ways.labels.push_back(route.label);
        }
        if (copy.settings.startsBy) {
            ways.chosen = *copy.settings.startsBy + 1;
        }
        rows.push_back(
            makeChoice(std::string{detailsStartsById}, "Starts by", {}, std::move(ways)));
    }
    if (copy.first && library::takesLaunchOptions(game)) {
        rows.push_back(
            makePage(std::string{detailsLaunchOptionsId}, "Launch options", {},
                     copy.settings.launchOptions.empty() ? "None" : copy.settings.launchOptions));
    }
    for (SettingsRow& row : rows) {
        row.id = copyRowId(game.id, row.id);
    }
    return rows;
}

/// Which game an added game is a port of.
std::vector<SettingsRow> portOfRows(const PageCopy& copy) {
    const library::Game& game = copy.game;
    if (game.source != library::Source::Own || !game.portOf.empty()) {
        return {};
    }
    SettingsRow row = withIcon(
        makePage(std::string{detailsPortOfId}, "Port of", "A port and its game are one entry",
                 game.versionOf.empty() ? std::string{"No other game"} : game.versionOf),
        Icon::Puzzle);
    row.id = copyRowId(game.id, row.id);
    if (copy.named) {
        row.label = copy.store + " is a port of";
    }
    return {std::move(row)};
}

/// Verify files for an installed Steam game: its files checked against Steam's, any missing or
/// wrong fetched again. While it runs it reads Verifying, and pressed shows it in Downloads.
std::vector<SettingsRow> verifyRows(const PageCopy& copy) {
    if (!copy.game.installed || !copy.game.source.info().verifies) {
        return {};
    }
    const std::optional<std::string>& verifying = copy.settings.verifying;
    if (verifying) {
        return {withIcon(action(detailsVerifyId, verifying->empty() ? std::string{"Verifying"}
                                                                    : "Verifying · " + *verifying),
                         Icon::Downloads)};
    }
    return {withIcon(action(detailsVerifyId, "Verify files", "Fetches any missing or damaged"),
                     Icon::Downloads)};
}

/// The game's entry in Applications.
std::vector<SettingsRow> appEntryRows(const PageCopy& copy) {
    const std::optional<std::string>& entry = copy.settings.appEntry;
    if (!entry) {
        return {};
    }
    return {withIcon(entry->empty() ? action(detailsAppEntryId, "Add to Applications",
                                             "Starts it from Finder and Spotlight")
                                    : action(detailsAppEntryId, "In Applications", *entry),
                     Icon::MonitorDown)};
}

/// A copy's file, what checks it, its entry in Applications and its saves.
std::vector<SettingsRow> fileRows(const PageCopy& copy) {
    const library::Game& game = copy.game;
    std::vector<SettingsRow> rows;
    if (ownedOutright(game)) {
        rows.push_back(withIcon(action(detailsChangeFileId, "Change file"), Icon::FolderDown));
    }
    std::ranges::move(verifyRows(copy), std::back_inserter(rows));
    std::ranges::move(appEntryRows(copy), std::back_inserter(rows));
    if (!copy.settings.copySaves.empty()) {
        rows.push_back(withIcon(
            makePage(std::string{detailsSavesId}, "Copy saves", {}, copy.settings.copySaves),
            Icon::Floppy));
    }
    if (!copy.settings.syncSaves.empty()) {
        rows.push_back(withIcon(action(detailsSyncSavesId, copy.settings.syncSaves), Icon::Sync));
    }
    for (SettingsRow& row : rows) {
        row.id = copyRowId(library::buildKey(game), row.id);
    }
    return rows;
}

/// The rows of one kind for each copy: the top one's bare when it is not named, the others' under
/// a heading per store while that copy is installed or on its way.
std::vector<SettingsRow> perCopy(const std::vector<PageCopy>& page,
                                 std::vector<SettingsRow> (*rowsOf)(const PageCopy&)) {
    std::vector<SettingsRow> rows;
    const PageCopy& top = page.front();
    if (!top.named) {
        std::ranges::move(rowsOf(top), std::back_inserter(rows));
    }
    for (const PageCopy& copy : page) {
        std::vector<SettingsRow> own =
            copy.named && (copy.game.installed || copy.settings.installing.has_value())
                ? rowsOf(copy)
                : std::vector<SettingsRow>{};
        if (!own.empty()) {
            rows.push_back(makeHeading(copy.store));
            std::ranges::move(own, std::back_inserter(rows));
        }
    }
    return rows;
}

/// What the game is in the library, on its Game settings page: its name and artwork, its versions,
/// and each copy's files and saves.
std::vector<SettingsCategory> libraryCategories(const std::vector<PageCopy>& page) {
    const library::Game& game = page.front().game;
    SettingsCategory looks{"Name and artwork", "Name and artwork", {}};
    const auto matchable = std::ranges::find_if(page, [](const PageCopy& copy) {
        return library::matchKindOf(copy.game) != library::MatchKind::None;
    });
    if (matchable != page.end()) {
        looks.rows.push_back(withIcon(
            makePage(copyRowId(matchable->game.id, detailsMatchId), "Match a different game",
                     "Matched now: " + library::matchedText(matchable->game), {}),
            Icon::Search));
    }
    looks.rows.push_back(withIcon(
        makePage(copyRowId(game.id, detailsArtworkId), "Choose artwork", {}, {}), Icon::Picture));
    looks.rows.push_back(
        withIcon(action(copyRowId(game.id, detailsRenameId), "Rename"), Icon::Pencil));
    SettingsCategory versions{"Versions", "Versions", {}};
    for (const PageCopy& copy : std::span{page}.subspan(1)) {
        versions.rows.push_back(
            copy.asNamed(withIcon(action(detailsDefaultId, "Make default"), Icon::QuickStar)));
    }
    for (const PageCopy& copy : page) {
        std::ranges::move(portOfRows(copy), std::back_inserter(versions.rows));
    }
    SettingsCategory files{"Files and saves", "Files and saves", perCopy(page, fileRows)};
    std::vector<SettingsCategory> categories;
    for (SettingsCategory* category : {&looks, &versions, &files}) {
        if (!category->rows.empty()) {
            categories.push_back(std::move(*category));
        }
    }
    return categories;
}

/// What Game settings holds besides its settings: the game's button mapping under Controls, how
/// each copy runs under Compatibility.
std::vector<SettingsCategory> settingsPageRows(const std::vector<PageCopy>& page) {
    const library::Game& game = page.front().game;
    std::vector<SettingsCategory> categories;
    if (game.source != library::Source::Remote) {
        categories.push_back(
            {std::string{settings::controlsSection},
             std::string{settings::controlsSection},
             {withIcon(makePage(copyRowId(game.id, detailsControlsId), "Button mapping", {}, {}),
                       Icon::QuickGamepad)}});
    }
    if (std::vector<SettingsRow> run = perCopy(page, runRows); !run.empty()) {
        categories.push_back({std::string{settings::compatibilitySection},
                              std::string{settings::compatibilitySection}, std::move(run)});
    }
    return categories;
}

std::vector<SettingsRow> settingsRows(const std::vector<PageCopy>& page) {
    const PageCopy& top = page.front();
    std::vector<SettingsRow> rows;
    if (top.game.source == library::Source::Rom && top.game.emulatorOptions.size() > 1) {
        rows.push_back(withIcon(
            makePage(std::string{detailsEmulatorId}, "Emulator", {}, emulatorText(top.game)),
            Icon::QuickGamepad));
    }
    rows.push_back(withIcon(makePage(std::string{detailsSettingsId}, "Game settings", {},
                                     top.settings.gameSettings.value_or(std::string{})),
                            Icon::QuickSliders));
    return rows;
}

/// What takes the game off this machine or out of the library.
std::vector<SettingsRow> uninstallRows(const library::Game& game) {
    if (ownedOutright(game)) {
        return {withIcon(action(detailsRemoveId, "Remove from library"), Icon::Close)};
    }
    if (game.installed && game.source.info().installs) {
        return {withIcon(action(detailsUninstallId, "Uninstall"), Icon::Trash)};
    }
    return {};
}

} // namespace

std::string copyRowId(std::string_view gameId, std::string_view id) {
    return std::string{copyRowPrefix} + std::string{gameId} + "#" + std::string{id};
}

CopyRow copyRowOf(const std::string& id) {
    const std::size_t mark = id.rfind('#');
    if (!id.starts_with(copyRowPrefix) || mark == std::string::npos) {
        return {id, {}};
    }
    return {id.substr(mark + 1), id.substr(copyRowPrefix.size(), mark - copyRowPrefix.size())};
}

bool playsNow(const library::Game& game) {
    return game.source == library::Source::Remote ? game.hostOnline && game.unavailable.empty()
                                                  : game.installed;
}

std::string versionPlayLabel(const library::Game& game, const std::string& name) {
    if (game.source != library::Source::Remote) {
        return versionVerb("Play", game, name);
    }
    if (library::runsOnItsHost(game)) {
        return launchVerb(game);
    }
    // "Play on Desk: DuckStation", or by what it runs as there when it has one way.
    const std::string way = !game.portName.empty()       ? game.portName
                            : game.remote.option.empty() ? library::versionPlatform(game)
                                                         : game.remote.option;
    return launchVerb(game) + (way.empty() ? "" : ": " + way);
}

GameDetails detailsOf(const library::Game& game, const GameMarks& marks,
                      std::chrono::system_clock::time_point now, const std::string& download,
                      bool ownWinePrefix, const GameSettingsView& settings,
                      const std::vector<CopyPart>& copies) {
    // The versions here make the page as if no other openSU had the game; theirs get rows of
    // their own. A game only other openSUs have is theirs to show.
    std::vector<PageCopy> page;
    std::vector<PageCopy> elsewhere;
    std::vector<PageCopy> ports;
    std::vector<library::Game> games;
    games.reserve(copies.size());
    std::ranges::transform(copies, std::back_inserter(games), &CopyPart::game);
    const std::vector<std::string> names = versionNames(games);
    std::set<std::string> seen;
    // What runs now goes before the other versions.
    std::vector<std::size_t> order(copies.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::ranges::stable_partition(order, [&copies](std::size_t at) {
        return runsWithinReach(copies[at].game);
    });
    std::vector<const library::Game*> running;
    for (const std::size_t at : order) {
        const CopyPart& copy = copies[at];
        if (library::runsOnItsHost(copy.game)) {
            // Its other ways to run there are no games of their own while it runs in one.
            if (std::ranges::any_of(running, [&copy](const library::Game* one) {
                    return one->hostId == copy.game.hostId && one->sourceId == copy.game.sourceId;
                })) {
                continue;
            }
            running.push_back(&copy.game);
        }
        std::vector<PageCopy>& part = copy.game.source == library::Source::Remote ? elsewhere
                                      : at > 0 && offeredPort(copy.game)          ? ports
                                                                                  : page;
        part.push_back(PageCopy{copy.game, copy.settings, copy.ownWinePrefix, true, names[at],
                                seen.insert(copy.game.id).second});
    }
    if (page.empty()) {
        page = std::move(elsewhere);
        elsewhere.clear();
    }
    if (page.empty()) {
        page.push_back(PageCopy{game, settings, ownWinePrefix, false, versionLabel(game)});
        if (library::runsOnItsHost(game)) {
            running.push_back(&game);
        }
    }
    if (page.size() == 1) {
        page.front().named = false;
    }
    GameDetails details;
    details.gameId = game.id;
    details.title = game.title;
    details.badge = badgeOf(game);
    details.art = game.artwork.empty() ? game.artworkWide : game.artwork;
    details.hero = game.artwork.empty() ? std::filesystem::path{} : game.artworkWide;
    details.wide = game.artworkWide;
    details.logo = game.logo;
    const PageCopy& top = page.front();
    const std::span<const PageCopy> others = std::span{page}.subspan(1);
    // Playing now goes before installing: a game that runs leads, then on a page with nothing
    // installed here what another openSU can stream, and the Install that would have led it next.
    const bool here = std::ranges::any_of(page, [](const PageCopy& copy) {
        return copy.game.installed;
    });
    const auto streamed = std::ranges::find_if(elsewhere, [here](const PageCopy& copy) {
        return here ? runsWithinReach(copy.game) : playsNow(copy.game);
    });
    const PageCopy& lead = streamed == elsewhere.end() ? top : *streamed;
    details.facts = factsOf(top, others, marks, now);
    for (const library::Game* game : running) {
        details.facts.insert(details.facts.begin(), detailsFact("Now", runningText(*game)));
    }
    if (!elsewhere.empty()) {
        std::string hosts;
        for (const PageCopy& copy : elsewhere) {
            if (hosts.find(copy.game.hostName) == std::string::npos) {
                hosts += (hosts.empty() ? "" : ", ") + copy.game.hostName;
            }
        }
        details.facts.push_back(detailsFact("Also on", hosts));
    }
    const auto add = [](std::vector<SettingsRow>& to, const PageCopy& copy,
                        std::vector<SettingsRow> rows) {
        for (SettingsRow& row : rows) {
            to.push_back(copy.asNamed(std::move(row)));
        }
    };
    std::vector<SettingsRow>& actions = details.actions;
    if (library::runsOnItsHost(lead.game)) {
        std::vector<SettingsRow> ways = seatRows(lead.game, running.size() > 1);
        details.launch = LaunchButton{ways.front().label, lead.game.id, ways.front().streams,
                                      ways.front().runner, copyRowOf(ways.front().id).id};
        std::move(ways.begin() + 1, ways.end(), std::back_inserter(actions));
    } else {
        details.launch = launchOf(lead);
    }
    const auto play = [&actions, &running](const PageCopy& copy) {
        if (library::runsOnItsHost(copy.game)) {
            std::ranges::move(seatRows(copy.game, running.size() > 1), std::back_inserter(actions));
            return;
        }
        const LaunchButton launch = launchOf(copy);
        SettingsRow row = action(copyRowId(launch.gameId, detailsLaunchId), launch.label);
        row.streams = launch.streams;
        row.runner = launch.runner;
        if (copy.game.source == library::Source::Remote) {
            row.note = copy.game.unavailable;
        }
        actions.push_back(std::move(row));
    };
    const auto installed = [](const PageCopy& copy) {
        return copy.game.installed || copy.game.source == library::Source::Remote;
    };
    const auto install = [](const PageCopy& copy) {
        const LaunchButton launch = launchOf(copy);
        SettingsRow row = action(copyRowId(launch.gameId, detailsInstallId), launch.label);
        row.runner = launch.runner;
        return row;
    };
    const auto leads = [&lead](const PageCopy& copy) {
        return &copy == &lead;
    };
    if (!leads(top)) {
        if (installed(top) || library::hasTwoBuilds(top.game)) {
            play(top);
        } else {
            actions.push_back(install(top));
        }
    }
    for (const PageCopy& copy : others) {
        // A game's other build installs from the page itself.
        if (installed(copy) || library::hasTwoBuilds(copy.game)) {
            play(copy);
            add(actions, copy, updateRows(copy.game, copy.settings.updating));
            add(actions, copy, hereRows(copy.game, page, marks));
        }
    }
    for (const PageCopy& copy : page) {
        if (copy.settings.suspended) {
            details.facts.insert(details.facts.begin(), detailsFact("Now", "Suspended"));
            add(actions, copy, {withIcon(action(detailsCloseId, "Close game"), Icon::Close)});
        }
    }
    add(actions, top, playRows(top));
    add(actions, top, updateRows(top.game, top.settings.updating));
    for (const PageCopy& copy : others) {
        if (!library::hasTwoBuilds(copy.game)) {
            add(actions, copy, installingRows(copy));
        }
    }
    if (marks.needsSteamHere) {
        actions.push_back(withIcon(action(detailsInstallHereId, "Install here", "Sign in to Steam"),
                                   Icon::Downloads));
    }
    for (const ElsewhereInstall& there : marks.elsewhere) {
        actions.push_back(
            withIcon(action(std::string{detailsInstallOnPrefix} + there.deviceId, there.label),
                     Icon::MonitorDown));
    }
    add(actions, top, hereRows(top.game, page, marks));
    for (const PageCopy& copy : elsewhere) {
        if (!leads(copy)) {
            play(copy);
        }
        for (SettingsRow& row : hereRows(copy.game, page, marks)) {
            row.id = copyRowId(copy.game.id, row.id);
            actions.push_back(std::move(row));
        }
    }
    for (const PageCopy& copy : ports) {
        const std::optional<std::string>& installing = copy.settings.installing;
        const std::string state = !installing           ? "Install"
                                  : installing->empty() ? "Installing"
                                                        : "Installing · " + *installing;
        SettingsRow row =
            action(copyRowId(copy.game.id, detailsInstallId),
                   copy.game.portName.empty() ? copy.game.title : copy.game.portName, state);
        row.note = copy.game.developer;
        row.runner =
            copy.game.artwork.empty()
                ? runnerMark(copy.game)
                : std::optional{RunnerMark{
                      .icon = {}, .picture = copy.game.artwork, .letters = {}, .remote = false}};
        details.ports.push_back(std::move(row));
        add(actions, copy, installingRows(copy));
    }
    if (const library::EmulatorOption* missing = emulatorToDownload(top.game)) {
        actions.push_back(withIcon(action(detailsDownloadId, "Download " + missing->name, download),
                                   Icon::Downloads));
    }
    actions.push_back(withIcon(
        action(detailsHomeId, marks.onHome ? "Remove from Home" : "Add to Home"), Icon::House));
    actions.push_back(
        withIcon(action(detailsHiddenId, marks.hidden ? "Show game" : "Hide game"), Icon::Eye));
    std::ranges::move(settingsRows(page), std::back_inserter(actions));
    for (const PageCopy& copy : page) {
        if (const std::optional<std::string>& unlocked = copy.settings.achievements) {
            SettingsRow row = withIcon(
                makePage(std::string{detailsAchievementsId}, "Achievements", {}, *unlocked),
                Icon::FolderTrophy);
            actions.push_back(&copy == &top ? std::move(row) : copy.asNamed(std::move(row)));
        }
        if (copy.settings.workshop) {
            SettingsRow row = withIcon(makePage(std::string{detailsWorkshopId}, "Workshop", {}, {}),
                                       Icon::Puzzle);
            actions.push_back(&copy == &top ? std::move(row) : copy.asNamed(std::move(row)));
        }
    }
    for (const PageCopy& copy : page) {
        if (copy.settings.mods) {
            SettingsRow row =
                withIcon(makePage(std::string{detailsModsId}, "Mods", {}, {}), Icon::Puzzle);
            actions.push_back(&copy == &top ? std::move(row) : copy.asNamed(std::move(row)));
        }
    }
    std::vector<SettingsRow>& more = details.more;
    // More is for the other versions that can still be installed and, at its bottom, for what
    // removes.
    for (const PageCopy& copy : others) {
        if (!installed(copy) && !library::hasTwoBuilds(copy.game)) {
            more.push_back(install(copy));
        }
    }
    if (!ports.empty()) {
        more.push_back(withIcon(
            makePage(std::string{detailsPortsId}, "Fan ports", {}, std::to_string(ports.size())),
            Icon::Puzzle));
    }
    for (const PageCopy& copy : page) {
        add(more, copy, uninstallRows(copy.game));
    }
    details.libraryRows = libraryCategories(page);
    details.settingsRows = settingsPageRows(page);
    if (!more.empty()) {
        actions.push_back(
            withIcon(makePage(std::string{detailsMoreId}, "More", {}, {}), Icon::More));
    }
    actions.push_back(withIcon(action(detailsBackId, "Back"), Icon::Back));
    return details;
}

const SettingsRow* factOf(const GameDetails& details, std::string_view label) {
    const auto found = std::ranges::find(details.facts, label, &SettingsRow::label);
    return found == details.facts.end() ? nullptr : &*found;
}

const SettingsRow* settingsRowOf(const GameDetails& details, std::string_view gameId,
                                 std::string_view id) {
    const std::string wanted = copyRowId(gameId, id);
    for (const std::vector<SettingsCategory>* part :
         {&details.settingsRows, &details.libraryRows}) {
        for (const SettingsCategory& category : *part) {
            const auto found = std::ranges::find(category.rows, wanted, &SettingsRow::id);
            if (found != category.rows.end()) {
                return &*found;
            }
        }
    }
    const auto found = std::ranges::find(details.more, wanted, &SettingsRow::id);
    return found == details.more.end() ? nullptr : &*found;
}

const SettingsRow* actionOf(const GameDetails& details, std::string_view id) {
    const auto found = std::ranges::find(details.actions, id, &SettingsRow::id);
    return found == details.actions.end() ? nullptr : &*found;
}

} // namespace opensu::ui
