// What a game's details page says: its facts, its cover and its launch button and action rows.
#include "game_details.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>

#include "check.hpp"
#include "library/game_builds.hpp"
#include "library/game_folder.hpp"
#include "library/own_games.hpp"
#include "library/rom_titles.hpp"
#include "library/store_builds.hpp"
#include "library/titles.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "version_names.hpp"

namespace {

using namespace opensu::ui;
using namespace std::chrono;
using opensu::library::EmulatorOption;
using opensu::library::Game;
using opensu::library::LaunchSpec;
using opensu::library::Source;
using opensu::test::expect;

const system_clock::time_point now = system_clock::from_time_t(1'800'000'000);

std::string valueOf(const GameDetails& details, const char* label) {
    const SettingsRow* fact = factOf(details, label);
    return fact == nullptr ? std::string{} : fact->value;
}

std::vector<std::string> labelsOf(const std::vector<SettingsRow>& rows) {
    std::vector<std::string> labels;
    labels.reserve(rows.size());
    for (const SettingsRow& row : rows) {
        labels.push_back(row.label);
    }
    return labels;
}

/// Game settings' own rows, every category's in order.
std::vector<SettingsRow> rowsOf(const GameDetails& details) {
    std::vector<SettingsRow> rows;
    for (const SettingsCategory& category : details.settingsRows) {
        rows.insert(rows.end(), category.rows.begin(), category.rows.end());
    }
    return rows;
}

/// Whether Game settings has each of `rows` for the copy `gameId`.
bool settingsOffer(const GameDetails& details, std::string_view gameId,
                   std::initializer_list<std::string_view> rows) {
    return std::ranges::all_of(rows, [&](std::string_view id) {
        return settingsRowOf(details, gameId, id) != nullptr;
    });
}

/// Whether More has only what installs a version, lists the ports, hides the game or removes one.
bool moreChoosesAddsOrRemoves(const GameDetails& details) {
    return std::ranges::all_of(details.more, [](const SettingsRow& row) {
        const std::string id = copyRowOf(row.id).id;
        return id == detailsDefaultId || id == detailsInstallId || id == detailsPortsId ||
               id == detailsHiddenId || id == detailsUninstallId || id == detailsRemoveId;
    });
}

/// What `game`'s Game settings page holds besides its settings.
std::vector<SettingsRow> settingsPageRows(const Game& game, bool ownWinePrefix) {
    return rowsOf(detailsOf(game, GameMarks{.hidden = false}, now, {}, ownWinePrefix));
}

const SettingsRow* winePrefixOf(const std::vector<SettingsRow>& rows) {
    const auto found = std::ranges::find(rows, "Wine prefix", &SettingsRow::label);
    return found == rows.end() ? nullptr : &*found;
}

Game hades() {
    Game game;
    game.id = "steam:1145360";
    game.source = Source::Steam;
    game.title = "Hades";
    game.installed = true;
    game.playtimeMinutes = 125;
    game.lastPlayed = now - hours{3};
    game.artwork = "/covers/hades.jpg";
    return game;
}

Game kirby(bool edenInstalled) {
    Game game;
    game.id = "rom:/r/Kirby.nsp";
    game.source = Source::Rom;
    game.sourceId = "switch";
    game.file = "/r/Kirby.nsp";
    game.title = "Kirby";
    game.installed = true;
    game.emulatorOptions = {
        EmulatorOption{
            "Eden", edenInstalled, LaunchSpec{"eden", {}}, "eden", false, {}, {}, {}, {}, false},
        EmulatorOption{"Ryujinx", false, {}, "ryujinx", false, {}, {}, {}, {}, false}};
    game.emulator = "Eden";
    return game;
}

void lastPlayed() {
    expect(lastPlayedText(std::nullopt, now) == "Never played", "no launch reads never played");
    expect(lastPlayedText(now - seconds{20}, now) == "Just now", "seconds ago is just now");
    expect(lastPlayedText(now - hours{3}, now) == "3 hours ago", "hours");
    expect(lastPlayedText(now - hours{24}, now) == "1 day ago", "a day is singular");
    expect(lastPlayedText(now - hours{24 * 90}, now).size() == 10, "months back is a date");
}

void aRomShowsItsEmulator() {
    Game rom;
    rom.id = "rom:/r/ffa.gb";
    rom.title = "Final Fantasy Adventure";
    rom.source = Source::Rom;
    rom.installed = true;
    rom.emulator = "mGBA (libretro)";
    rom.emulatorOptions.resize(2);
    rom.emulatorOptions[0].name = "mGBA";
    rom.emulatorOptions[1].name = "mGBA (libretro)";
    const auto emulatorRow = [&rom] {
        const GameDetails details = detailsOf(rom, GameMarks{.hidden = false}, now, {}, false, {});
        const auto row = std::ranges::find(details.actions, detailsEmulatorId, &SettingsRow::id);
        return row == details.actions.end() ? std::string{} : row->value;
    };
    expect(emulatorRow().starts_with("mGBA (libretro)"), "a ROM's page says what it runs on");
    rom.emulatorOptions.resize(1);
    expect(emulatorRow().empty(), "with one emulator there is nothing to choose");
}

void ownedInTwoStores() {
    Game steam = hades();
    steam.updateAvailable = true;
    Game epic = hades();
    epic.id = "epic:hades";
    epic.source = Source::Epic;
    epic.installed = false;
    epic.lastPlayed.reset();
    const std::vector<CopyPart> copies{{steam, false, {}}, {epic, false, {}}};
    const GameDetails details =
        detailsOf(steam, GameMarks{.hidden = false}, now, {}, false, {}, copies);
    expect(details.launch.label == "Play (Steam)", "the top copy's Play leads");
    expect(moreChoosesAddsOrRemoves(details) && details.more.size() == 3,
           "More installs the one that is not here and uninstalls the one that is");
    expect(settingsOffer(details, steam.id,
                         {detailsMatchId, detailsArtworkId, detailsRenameId, detailsVerifyId}),
           "Game settings changes what the game is and checks its files");
    const CopyRow install = copyRowOf(details.more[0].id);
    expect(install.gameId == "epic:hades" && install.id == detailsInstallId,
           "a row names its copy");
    expect(copyRowOf(std::string{detailsBackId}).gameId.empty(), "a row of the page names none");
    Game away = epic;
    away.source = Source::Steam;
    away.id = "steam:other";
    const std::vector<CopyPart> uninstalled{{away, false, {}}, {epic, false, {}}};
    const GameDetails nothing =
        detailsOf(away, GameMarks{.hidden = false}, now, {}, false, {}, uninstalled);
    expect(nothing.launch.label == "Install (Steam)" &&
               labelsOf(nothing.more) == std::vector<std::string>{"Install (Epic)", "Hide game"},
           "with nothing installed More offers the other version's Install and nothing to remove");
    epic.installed = true;
    epic.updateAvailable = true;
    Game rom = kirby(true);
    rom.title = steam.title;
    const GameDetails here = detailsOf(steam, GameMarks{}, now, {}, false, {},
                                       {{steam, false, {}}, {epic, false, {}}, {rom, false, {}}});
    expect(labelsOf(here.actions)[0] == "Play (Epic)" &&
               labelsOf(here.actions)[1] == "Update (Epic)" &&
               labelsOf(here.actions)[2] == "Play (Nintendo Switch \xC2\xB7 Eden)" &&
               copyRowOf(here.actions[2].id).id == detailsLaunchId,
           "every installed version has its Play on the page, its Update after it");
    expect(std::ranges::none_of(labelsOf(here.more),
                                [](const std::string& label) {
                                    return label.starts_with("Play") || label.starts_with("Inst");
                                }),
           "and More has none of them");
    Game otherRom = rom;
    otherRom.id = "rom:other";
    const GameDetails discs =
        detailsOf(rom, GameMarks{}, now, {}, false, {}, {{rom, false, {}}, {otherRom, false, {}}});
    expect(copyRowOf(discs.more[0].id).id == detailsDefaultId &&
               copyRowOf(discs.more[0].id).gameId == "rom:other" &&
               actionOf(discs, detailsMoreId) != nullptr,
           "More makes another version the default where nothing can be installed or removed");
    expect(valueOf(details, "Last played") == "3 hours ago" &&
               factOf(details, "Last played (Epic)") == nullptr &&
               valueOf(details, "Other versions") == "Epic",
           "the facts are the version Play starts, the others named");
}

void storeGame() {
    const GameDetails details = detailsOf(hades(), GameMarks{.hidden = false, .onHome = true}, now);
    expect(details.title == "Hades" && details.badge == "Steam", "title and store badge");
    expect(details.art == "/covers/hades.jpg", "the cover is the game's own");
    expect(valueOf(details, "Status") == "Installed", "installed state");
    expect(valueOf(details, "Last played") == "3 hours ago", "last played");
    expect(valueOf(details, "Play time") == "2 h 5 min", "play time");
    expect(factOf(details, "Emulator") == nullptr, "a store game has no emulator fact");
    expect(details.launch.label == "Play", "an installed game plays");
    expect(moreChoosesAddsOrRemoves(details) && details.more.size() == 2,
           "a one-store game's More hides and uninstalls it");
    GameSettingsView verifying;
    verifying.verifying = "30%";
    const GameDetails checking =
        detailsOf(hades(), GameMarks{.hidden = false}, now, {}, false, verifying);
    expect(settingsRowOf(checking, hades().id, detailsVerifyId)->label == "Verifying · 30%",
           "while its files are checked, Verify files says so and how far");
    expect(actionOf(details, detailsHomeId)->label == "Remove from Home",
           "a game on Home offers to be taken off it");
    expect(std::ranges::none_of(settingsPageRows(hades(), false),
                                [](const SettingsRow& row) {
                                    const std::string id = copyRowOf(row.id).id;
                                    return id == detailsVerifyId || id == detailsRenameId;
                                }),
           "over the running game Game settings renames and checks nothing");
    Game wide = hades();
    wide.artworkWide = "/covers/hades-wide.jpg";
    expect(detailsOf(wide, GameMarks{.hidden = false}, now).hero == "/covers/hades-wide.jpg",
           "beside a cover the wide picture is the backdrop");
    wide.logo = "/covers/hades-logo.png";
    expect(detailsOf(wide, GameMarks{.hidden = false}, now).wide == wide.artworkWide &&
               detailsOf(wide, GameMarks{.hidden = false}, now).logo == wide.logo,
           "a page headed by it has the picture and the logo");
    expect(details.hero.empty(), "no wide picture, no backdrop");
    wide.artwork.clear();
    expect(detailsOf(wide, GameMarks{.hidden = false}, now).art == "/covers/hades-wide.jpg" &&
               detailsOf(wide, GameMarks{.hidden = false}, now).hero.empty(),
           "without a cover the wide picture shows, and not twice");
}

void states() {
    Game missing = hades();
    missing.installed = false;
    const GameDetails details = detailsOf(missing, GameMarks{.hidden = true}, now);
    expect(details.launch.label == "Install", "a game that is not installed offers Install");
    expect(valueOf(details, "Status") == "Not installed, hidden", "hidden shows");
    expect(labelsOf(details.more) == std::vector<std::string>{"Show game"},
           "a hidden game offers to be shown");
    expect(actionOf(details, detailsHomeId)->label == "Add to Home",
           "a game off Home offers to be added");
    Game updatable = hades();
    updatable.updateAvailable = true;
    const GameDetails update = detailsOf(updatable, GameMarks{.hidden = false}, now);
    expect(update.actions.front().id == detailsUpdateId &&
               valueOf(update, "Status") == "Installed, update available",
           "an update follows Play, and the status says so");
}

void romEmulator() {
    const GameDetails details = detailsOf(kirby(true), GameMarks{.hidden = false}, now);
    expect(details.badge == "Nintendo Switch" || details.badge == "Switch",
           "a ROM's badge is its system");
    expect(valueOf(details, "Emulator") == "Eden · installed",
           "the emulator fact names it and says it is installed");
    expect(actionOf(details, detailsMoreId) != nullptr &&
               labelsOf(details.more) == std::vector<std::string>{"Hide game"},
           "a ROM of one version has a More, which hides it");
    expect(valueOf(details, "File") == kirby(true).file.string(), "and says where its file is");
    const GameDetails missing = detailsOf(kirby(false), GameMarks{.hidden = false}, now);
    expect(valueOf(missing, "Emulator") == "Eden · not installed",
           "an emulator that is not installed says so");
    Game unpicked = kirby(true);
    unpicked.emulator.clear();
    const GameDetails unpickedDetails = detailsOf(unpicked, GameMarks{.hidden = false}, now);
    GameSettingsView settings;
    settings.emulatorSource = "Set for this game";
    settings.gameSettings = "Same as every game";
    settings.copySaves = "Eden, Ryujinx";
    const GameDetails sourced =
        detailsOf(kirby(true), GameMarks{.hidden = false}, now, {}, false, settings);
    expect(valueOf(sourced, "Emulator") == "Eden · installed · Set for this game" &&
               actionOf(sourced, detailsSettingsId)->value == "Same as every game",
           "where the pick comes from shows, and the Game settings row reads what changed");
    const SettingsRow* saves = settingsRowOf(sourced, kirby(true).id, detailsSavesId);
    expect(saves != nullptr && saves->kind == RowKind::Page && saves->value == "Eden, Ryujinx" &&
               settingsRowOf(unpickedDetails, unpicked.id, detailsSavesId) == nullptr,
           "Copy saves names the emulators keeping a save, and is left out while none is named");
}

void arcadeRomset() {
    Game avsp;
    avsp.id = "rom:/r/Arcade/avsp.zip";
    avsp.source = Source::Rom;
    avsp.sourceId = "arcade";
    avsp.installed = true;
    avsp.emulatorOptions = {EmulatorOption{"FinalBurn Neo",
                                           false,
                                           {},
                                           "fbneo",
                                           true,
                                           {},
                                           opensu::library::RomsetFit::Mismatch,
                                           "lacks 1 of 16 files: avsp.key",
                                           {},
                                           false},
                            EmulatorOption{"MAME 2010",
                                           false,
                                           {},
                                           "mame2010",
                                           true,
                                           {},
                                           opensu::library::RomsetFit::Mismatch,
                                           "lacks 2 of 15 files: a, b",
                                           {},
                                           false}};
    avsp.romset = "No arcade core matches this romset";
    avsp.romsetNearest = "MAME 2010 lacks 2 of 15 files: a, b";
    avsp.unavailable = avsp.romset;
    const GameDetails none = detailsOf(avsp, GameMarks{.hidden = false}, now);
    expect(valueOf(none, "Romset") == "No arcade core matches this romset" &&
               valueOf(none, "Nearest") == "MAME 2010 lacks 2 of 15 files: a, b" &&
               valueOf(none, "Emulator") == "none for this romset",
           "a romset no core matches says so and names the nearest core's gap");
    expect(emulatorToDownload(avsp) == nullptr,
           "a core the romset does not match is not offered for download");
    avsp.emulator = "FinalBurn Neo";
    const GameDetails picked = detailsOf(avsp, GameMarks{.hidden = false}, now, "42% · A cancels");
    expect(emulatorToDownload(avsp) == &avsp.emulatorOptions[0] &&
               valueOf(picked, "Emulator") ==
                   "FinalBurn Neo · not installed · romset does not match",
           "a core the player picked is offered even when the romset does not match");
    expect(picked.actions.front().id == detailsDownloadId &&
               picked.actions.front().label == "Download FinalBurn Neo" &&
               picked.actions.front().value == "42% · A cancels",
           "the download follows Play and reads its progress");
    avsp.emulatorOptions[1].romset = opensu::library::RomsetFit::Matches;
    avsp.emulator = "MAME 2010";
    expect(valueOf(detailsOf(avsp, GameMarks{.hidden = false}, now), "Emulator") ==
               "MAME 2010 · not installed · romset matches",
           "the emulator fact says the romset matches");
}

void winePrefix() {
    Game windows = hades();
    windows.id = "gog:2";
    windows.source = Source::Gog;
    windows.windowsInstall = true;
    const std::vector<SettingsRow> rows = settingsPageRows(windows, false);
    const SettingsRow* shared = winePrefixOf(rows);
    expect(shared != nullptr && shared->value == sharedPrefix &&
               copyRowOf(shared->id).gameId == "gog:2" &&
               std::ranges::none_of(rows,
                                    [](const SettingsRow& row) {
                                        return row.kind == RowKind::Heading;
                                    }),
           "a one-store Windows install shows its prefix on Game settings, with no store section");
    const std::vector<SettingsRow> own = settingsPageRows(windows, true);
    expect(winePrefixOf(own)->value == ownPrefix, "a game with its own prefix says so");
    const std::vector<SettingsRow> plain = settingsPageRows(hades(), false);
    expect(winePrefixOf(plain) == nullptr, "a game that does not run under Wine has no prefix row");
    Game fumarole = windows;
    fumarole.id = "steam:2";
    fumarole.source = Source::Steam;
    fumarole.fromFumarole = true;
    expect(winePrefixOf(settingsPageRows(fumarole, false)) == nullptr,
           "a Windows install fumarole runs has no prefix row: fumarole picks it");

    Game epic = windows;
    epic.id = "epic:2";
    epic.source = Source::Epic;
    const std::vector<CopyPart> copies{{windows, false, {}}, {epic, true, {}}};
    const std::vector<SettingsRow> sections =
        rowsOf(detailsOf(windows, GameMarks{.hidden = false}, now, {}, false, {}, copies));
    const auto gog = std::ranges::find(sections, "GOG", &SettingsRow::label);
    const auto epics = std::ranges::find(sections, "Epic", &SettingsRow::label);
    expect(gog != sections.end() && gog->kind == RowKind::Heading && epics != sections.end() &&
               (gog + 1)->label == "Wine prefix" && (gog + 1)->value == sharedPrefix &&
               (epics + 1)->label == "Wine prefix" && (epics + 1)->value == ownPrefix,
           "what differs by copy stands under a heading per store");
    Game plainCopy = hades();
    plainCopy.installed = false;
    const std::vector<CopyPart> nothing{{windows, false, {}}, {plainCopy, false, {}}};
    const std::vector<SettingsRow> oneOwn =
        rowsOf(detailsOf(windows, GameMarks{.hidden = false}, now, {}, false, {}, nothing));
    expect(std::ranges::find(oneOwn, "Steam", &SettingsRow::label) == oneOwn.end(),
           "a store with nothing of its own has no section");
}

/// A game whose store has a build of this OS's own and a Windows one.
void bothBuildsOnThePage() {
    using opensu::library::buildsOf;
    Game both = hades();
    both.id = "gog:3";
    both.source = Source::Gog;
    both.installed = false;
    both.builds = {.windows = true, .linuxNative = true, .mac = true};
    const std::string system{opensu::library::ownSystemName};
    const auto pageOf = [](const std::vector<Game>& games) {
        std::vector<CopyPart> copies;
        copies.reserve(games.size());
        for (const Game& game : games) {
            copies.push_back({game, false, {}});
        }
        return detailsOf(games.front(), GameMarks{}, now, {}, false, {}, copies);
    };
    const auto buttons = [](const GameDetails& details) {
        std::vector<std::string> labels{details.launch.label};
        for (const SettingsRow& row : details.actions) {
            if (copyRowOf(row.id).id == detailsLaunchId) {
                labels.push_back(row.label);
            }
        }
        return labels;
    };
    if (!opensu::library::offersBuildChoice(both.builds)) {
        expect(buildsOf(both).size() == 1, "where Windows builds are this OS's own there is one");
        return;
    }
    expect(buttons(pageOf(buildsOf(both))) ==
               std::vector<std::string>{"Install " + system, "Install Windows"},
           "each build installs from the page itself");
    both.installed = true;
    expect(buttons(pageOf(buildsOf(both))) ==
               std::vector<std::string>{"Play " + system, "Install Windows"},
           "with one here, the other still installs");
    both.otherBuild = opensu::library::BuildInstall{.windowsInstall = true};
    const GameDetails installed = pageOf(buildsOf(both));
    expect(buttons(installed) == std::vector<std::string>{"Play " + system, "Play Windows"},
           "with both here, both play");
    expect(labelsOf(installed.more) ==
               std::vector<std::string>{"Make default (Windows)", "Hide game",
                                        "Uninstall (" + system + ")", "Uninstall (Windows)"},
           "the other can be made the default, and each is uninstalled on its own");
    std::vector<Game> stores = buildsOf(both);
    stores.push_back(hades());
    expect(buttons(pageOf(stores)) == std::vector<std::string>{"Play (GOG \xC2\xB7 " + system + ")",
                                                               "Play (GOG \xC2\xB7 Windows)",
                                                               "Play (Steam)"},
           "beside another store's copy each says its store too");
    Game windowsOnly = both;
    windowsOnly.otherBuild.reset();
    windowsOnly.builds = {.windows = true};
    expect(buttons(detailsOf(windowsOnly, GameMarks{}, now)) == std::vector<std::string>{"Play"},
           "a game with one system's build has one Play");
}

void ownGame() {
    Game game;
    game.id = "own:3";
    game.source = Source::Own;
    game.sourceId = "3";
    game.title = "Celeste";
    game.file = "/games/Celeste/Celeste.exe";
    game.installed = true;
    game.windowsInstall = true;
    const GameDetails details = detailsOf(game, GameMarks{.hidden = false}, now);
    expect(details.badge == "Your games" && valueOf(details, "File") == game.file.string(),
           "an added game says it is the player's and which file it starts");
    expect(moreChoosesAddsOrRemoves(details) && details.more.size() == 2,
           "More hides it or takes it out of the library");
    expect(settingsOffer(details, game.id, {detailsRenameId, detailsChangeFileId, detailsPortOfId}),
           "Game settings renames it, changes its file and says which game it is a port of");
    const std::vector<SettingsRow> kept = settingsPageRows(game, false);
    expect(winePrefixOf(kept) == nullptr, "and no Wine prefix: it has its own");
    expect(valueOf(details, "Steam app") == "None matched", "no Steam app is said");

    game.file.clear();
    const GameDetails unknown = detailsOf(game, GameMarks{.hidden = false}, now);
    game.artworkKey = "2050650";
    expect(valueOf(detailsOf(game, GameMarks{.hidden = false}, now), "Steam app") == "2050650",
           "the Steam app it is matched to is said");
    expect(settingsRowOf(unknown, game.id, detailsChangeFileId) != nullptr,
           "a game whose file is not known can be given one");
}

void versionLabels() {
    using opensu::ui::versionLabel;
    const std::string system{opensu::library::ownSystemName};
    Game own;
    own.source = Source::Own;
    own.appImage = true;
    expect(versionLabel(own) == system + " \xC2\xB7 AppImage", "an AppImage says so");
    own.title = "Tropical Freeze";
    own.file = "/g/Country-Box-linux-x86_64.AppImage";
    expect(versionLabel(own) == "Country-Box", "a game another program runs names the program");
    own.title = "Country Box";
    expect(versionLabel(own) == system + " \xC2\xB7 AppImage", "one that is the program does not");
    own.appImage = false;
    expect(versionLabel(own) == system, "a program is this OS's");
    own.winePrefix = "/games/prefix";
    expect(versionLabel(own) == "Windows \xC2\xB7 Wine",
           "one in another launcher's Wine prefix runs under Wine");
    Game exe;
    exe.source = Source::Own;
    exe.windowsInstall = true;
    expect(versionLabel(exe) == "Windows \xC2\xB7 Wine", "an added .exe runs under Wine");
    Game fumarole;
    fumarole.source = Source::Steam;
    fumarole.fromFumarole = true;
    expect(versionLabel(fumarole) == "Steam \xC2\xB7 fumarole",
           "a Steam game fumarole installed says fumarole runs it");
    opensu::library::Game remote;
    remote.source = opensu::library::Source::Remote;
    remote.hostName = "Desk";
    remote.remote.platform = "PlayStation";
    remote.remote.option = "DuckStation";
    expect(versionLabel(remote) == "On Desk \xC2\xB7 PlayStation \xC2\xB7 DuckStation",
           "another " OPENSU_DISPLAY_NAME "'s version says where, what it runs as and how");
}

/// The versions here lay out as if no other openSU had the game; another's copy has its own
/// rows.
void remoteBeside() {
    Game here = hades();
    here.installed = false;
    here.lastPlayed.reset();
    Game desk = hades();
    desk.id = "lan:desk:steam:hades";
    desk.source = Source::Remote;
    desk.hostId = "desk";
    desk.hostName = "Desk";
    desk.remote.source = "steam";
    desk.remote.platform = "Steam";
    const GameMarks marks{.hidden = false, .copying = {{desk.id, ""}}};
    const std::vector<CopyPart> copies{{desk, false, {}}, {here, false, {}}};
    const GameDetails details = detailsOf(desk, marks, now, {}, false, {}, copies);
    expect(details.launch.label == "Play on Desk: Steam",
           "what can be streamed now goes before installing it here");
    expect(labelsOf(details.actions) == std::vector<std::string>{"Install", "Copy to this device",
                                                                 "Add to Home", "Game settings",
                                                                 "More", "Back"} &&
               labelsOf(details.more) == std::vector<std::string>{"Hide game"},
           "Install comes right after what streams it, on the page itself");
    expect(!details.actions[0].streams && !details.actions[1].streams && details.launch.streams,
           "only the play on the other " OPENSU_DISPLAY_NAME " streams");
    const std::optional<RunnerMark>& launchMark = details.actions[0].runner;
    expect(launchMark && launchMark->icon == Icon::Steam && !launchMark->remote,
           "Install shows the library it installs from");
    const std::optional<RunnerMark>& deskMark = details.launch.runner;
    expect(deskMark && deskMark->icon == Icon::Steam && deskMark->remote,
           "the other " OPENSU_DISPLAY_NAME "'s play shows its library beside the stream icon");
    expect(details.launch.gameId == desk.id && copyRowOf(details.actions[0].id).gameId == here.id &&
               copyRowOf(details.actions[1].id).gameId == desk.id,
           "each acts on its own copy");
    Game offline = desk;
    offline.unavailable = "Desk cannot stream it";
    const GameDetails refused =
        detailsOf(here, marks, now, {}, false, {}, {{offline, false, {}}, {here, false, {}}});
    expect(refused.launch.label == "Install", "one that cannot be streamed now does not lead");
    expect(valueOf(details, "Also on") == "Desk" && valueOf(details, "Status") == "Not installed",
           "the facts are this device's, with where else it is");

    const std::vector<CopyPart> alone{{desk, false, {}}};
    const GameDetails only = detailsOf(desk, marks, now, {}, false, {}, alone);
    expect(only.launch.label == "Play on Desk: Steam" && only.launch.streams,
           "a game only another " OPENSU_DISPLAY_NAME " has plays there, streamed");
    expect(valueOf(only, "Status") == "Installed on Desk", "and is installed there, not here");
}

/// A game installed here that Desk runs, played on Deck.
void runsElsewhere() {
    const Game here = hades();
    Game desk = hades();
    desk.id = "lan:desk:steam:hades";
    desk.source = Source::Remote;
    desk.sourceId = "steam:hades";
    desk.hostId = "desk";
    desk.hostName = "Desk";
    desk.remote.source = "steam";
    desk.remote.platform = "Steam";
    desk.playingAs = {"ana"};
    const auto pageOf = [&here, &desk] {
        return detailsOf(here, GameMarks{}, now, {}, false, {},
                         {{here, false, {}}, {desk, false, {}}});
    };
    expect(valueOf(pageOf(), "Now") == "Running on Desk",
           "a host that does not say where it is played is named alone");
    expect(valueOf(detailsOf(desk, GameMarks{}, now, {}, false, {}, {}), "Now") ==
               "Running on Desk",
           "as does the page of a game only that host has");
    desk.seats = {.on = {"Deck"}};
    const GameDetails details = pageOf();
    expect(valueOf(details, "Now") == "Running on Desk, played on Deck",
           "the page says where it runs and where it is played");
    expect(details.launch.label == "Join" && details.launch.gameId == desk.id,
           "Join comes before the copy that is here");
    expect(details.actions[0].label == "Continue here" && details.actions[1].label == "Play",
           "then moving it here, then the copy here");
    desk.seats.there = true;
    expect(valueOf(pageOf(), "Now") == "Running on Desk, played there and on Deck",
           "the host's own player is said too");
    desk.seats.full = true;
    expect(pageOf().launch.label == "Continue here", "a full game cannot be joined");
    desk.seats = {.here = true};
    expect(pageOf().launch.label == "Resume" &&
               std::ranges::count(labelsOf(pageOf().actions), "Continue here") == 0,
           "the device that plays it goes back to it");
    desk.seats = {};
    desk.unavailable = "Desk cannot stream it";
    expect(pageOf().launch.label == "Play", "one that cannot be reached does not lead");
}

/// A game with two ports on offer and one installed.
void portsBehindOneRow() {
    const auto port = [](const char* name, bool installed) {
        Game game = hades();
        game.id = std::string{"plugin-recomps:"} + name;
        game.source = Source::Own;
        game.title = name;
        game.portName = name;
        game.versionOf = "Hades";
        game.installed = installed;
        return game;
    };
    const std::vector<CopyPart> copies{{hades(), false, {}},
                                       {port("Moonglow", true), false, {}},
                                       {port("Duskfall", false), false, {}},
                                       {port("Starling", false), false, {}}};
    const GameDetails details = detailsOf(hades(), GameMarks{}, now, {}, false, {}, copies);
    const auto row = std::ranges::find(details.more, detailsPortsId, &SettingsRow::id);
    expect(row != details.more.end() && row->value == "2" &&
               actionOf(details, detailsPortsId) == nullptr,
           "the ports that are not here stand behind one row on More");
    expect(labelsOf(details.ports) == std::vector<std::string>{"Duskfall", "Starling"} &&
               details.ports[0].value == "Install",
           "which lists each with its Install");
    expect(labelsOf(details.actions)[0] == "Play (Moonglow)",
           "an installed one plays by its own name");
    expect(std::ranges::none_of(details.more,
                                [](const opensu::ui::SettingsRow& listed) {
                                    return listed.label.find("Duskfall") != std::string::npos;
                                }),
           "one on offer is no version yet");
}

Game disc(const char* file) {
    Game rom;
    rom.id = std::string{"rom:"} + file;
    rom.source = Source::Rom;
    rom.sourceId = "psx";
    rom.title = "Harbour";
    rom.installed = true;
    rom.file = file;
    return rom;
}

void versionsOfOneConsole() {
    using opensu::ui::versionNames;
    const Game usa = disc("/r/psx/Harbour (USA).cue");
    const Game europe = disc("/r/psx/Harbour (Europe).cue");
    Game steam = hades();
    expect(versionNames({usa, steam, europe}) ==
               std::vector<std::string>{"PlayStation \xC2\xB7 USA", "Steam",
                                        "PlayStation \xC2\xB7 Europe"},
           "two discs are told apart by their tags, and only they");
    expect(versionNames({usa, steam}).front() == "PlayStation", "one alone needs none");
    Game linux = hades();
    linux.source = Source::Own;
    linux.portName = "Revamped";
    linux.file = "/ports/harbour";
    Game packed = linux;
    packed.appImage = true;
    expect(versionNames({linux, usa}).front() == "Revamped", "a port goes by its label");
    expect(versionNames({linux, packed}).front().ends_with(" \xC2\xB7 Revamped"),
           "two of one label add what they run on");
    Game added = linux;
    added.portName.clear();
    added.file = "/usr/bin/uv";
    added.title = "Harbour II";
    Game longer = added;
    longer.file = "/usr/bin/python3";
    longer.title = "Harbour II: Night";
    const std::vector<std::string> titled = versionNames({added, longer});
    expect(
        titled.back() == titled.front() + " \xC2\xB7 Night",
        "two added games go by what differs in their titles, not by the program that starts them");
    longer.title = "Harbour III";
    expect(versionNames({added, longer}).back().ends_with(" \xC2\xB7 III"), "in whole words");
    expect(versionNames({usa, disc("/r/psx/Harbour (USA).chd")}).back() ==
               "PlayStation \xC2\xB7 Harbour (USA).chd",
           "two of the same tags by their files");
    expect(versionNames({usa, disc("/old/Harbour (USA).cue")}).back() == "PlayStation \xC2\xB7 old",
           "two of the same file name by their folders");
    const std::vector<CopyPart> copies{{usa, false, {}}, {europe, false, {}}};
    const GameDetails details = detailsOf(usa, GameMarks{}, now, {}, false, {}, copies);
    expect(details.actions[0].label == "Play (PlayStation \xC2\xB7 Europe)" &&
               valueOf(details, "Other versions") == "PlayStation \xC2\xB7 Europe",
           "the page's rows say which");
}

void anotherVersionInstalls() {
    const Game rom = disc("/r/psx/Harbour (USA).cue");
    Game epic = hades();
    epic.id = "epic:harbour";
    epic.source = Source::Epic;
    epic.installed = false;
    GameSettingsView underWay;
    underWay.installing = "40%";
    std::vector<CopyPart> copies{{rom, false, {}}, {epic, false, underWay}};
    const auto rowOf = [&copies, &rom](std::size_t at = 0) {
        return detailsOf(rom, GameMarks{}, now, {}, false, {}, copies).actions.at(at);
    };
    const SettingsRow row = rowOf();
    expect(row.label == "Installing (Epic)" && row.value == "40%" &&
               copyRowOf(row.id).gameId == epic.id && copyRowOf(row.id).id == detailsInstallId,
           "the install of a version Play does not start is on the page");
    copies[1].game.installed = true;
    copies[1].game.updateAvailable = true;
    copies[1].settings.installing.reset();
    expect(rowOf().label == "Play (Epic)" && rowOf(1).label == "Update (Epic)" &&
               rowOf(2).id == detailsHomeId,
           "installed, it has its Play, and its waiting update after it");
    copies[1].settings.updating = "7%";
    expect(rowOf(1).label == "Updating \xC2\xB7 7% (Epic)", "one that runs is on the page");
}

/// One AppImage with two games, added as both, beside the ROMs of both, one of them just played.
void portBesideItsRom() {
    namespace fs = std::filesystem;
    namespace own = opensu::library::own;
    if (opensu::library::folder::thisHost() != opensu::library::folder::Host::Linux) {
        return;
    }
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "port_beside_rom"};
    const fs::path& root = scratch.path();
    const fs::path program = root / "Games" / "Country-Box" / "Country-Box-linux-x86_64.AppImage";
    fs::create_directories(program.parent_path());
    fs::create_directories(root / "applications");
    std::ofstream{program} << "#!/bin/sh\n";
    fs::permissions(program, fs::perms::owner_all);
    const own::Records records{root / "own-games.json"};
    for (const auto& [title, arg] :
         {std::pair{"Donkey Kong Country Returns HD", "--returns"},
          std::pair{"Donkey Kong Country: Tropical Freeze", "--freeze"}}) {
        const fs::path file = root / "applications" / (std::string{arg + 2} + ".desktop");
        std::ofstream{file} << "[Desktop Entry]\nType=Application\nName=" << title
                            << "\nExec=env A=1 " << program.string() << " " << arg
                            << "\nCategories=Game;\n";
        if (const auto entry = opensu::library::folder::shortcutEntry(file)) {
            records.add(*entry);
        }
    }
    own::Provider provider{records,
                           {root / "no-lutris", root / "no-lutris"},
                           {root / "Games"},
                           {},
                           root / "applications"};
    std::vector<Game> games = provider.list(std::stop_token{});
    expect(games.size() == 2, "the found AppImage is no third game");
    for (const char* file : {"Donkey Kong Country Tropical Freeze [0100C1F0051B6000][v0]",
                             "Donkey Kong Country Returns HD"}) {
        Game game;
        game.id = std::string{"rom:/roms/switch/"} + file;
        game.source = Source::Rom;
        game.sourceId = "switch";
        game.title = opensu::library::roms::cleanTitle(file);
        game.emulator = "Eden";
        game.installed = true;
        game.lastPlayed = now - hours{1};
        games.push_back(std::move(game));
    }
    const opensu::library::TitleCopies titles{games};
    expect(gameTitles(games).size() == 2, "each game is one entry");
    for (const std::size_t rom : {2U, 3U}) {
        const Game& top = *titles.top(games[rom]);
        std::vector<CopyPart> copies;
        for (const Game* copy : titles.ordered(top)) {
            copies.push_back({*copy, false, {}});
        }
        const GameDetails details = detailsOf(top, GameMarks{}, now, {}, false, {}, copies);
        expect(top.source == Source::Rom && copies.size() == 2, "the version played last leads");
        expect(std::ranges::count(labelsOf(details.actions), "Play (Country-Box)") == 1,
               "and the port's Play stands under it, on the page itself");
    }
}

} // namespace

int main() try {
    versionLabels();
    versionsOfOneConsole();
    anotherVersionInstalls();
    ownGame();
    lastPlayed();
    storeGame();
    aRomShowsItsEmulator();
    ownedInTwoStores();
    states();
    romEmulator();
    arcadeRomset();
    winePrefix();
    bothBuildsOnThePage();
    remoteBeside();
    runsElsewhere();
    portsBehindOneRow();
    portBesideItsRom();
    std::puts("game_details: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
