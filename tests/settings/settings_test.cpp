// The settings file: defaults, a round trip, and what a damaged file does.
#include "settings/settings.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::settings::Settings;
using opensu::settings::Store;
using opensu::test::expect;

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}

std::string read(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

Settings unpinned() {
    Settings settings;
    settings.pinLibraryDock = false;
    return settings;
}

opensu::library::Game hades() {
    opensu::library::Game game;
    game.id = "steam:1";
    game.title = "Hades";
    return game;
}

void defaults(const fs::path& root) {
    const Store store{root / "none" / "settings.json"};
    expect(store.load() == Settings{}, "no file gives the defaults");
}

void roundTrip(const fs::path& root) {
    const Store store{root / "nested" / "dir" / "settings.json"};
    std::string error;
    expect(store.save(unpinned(), error), "a save makes its directories and writes");
    expect(store.load() == unpinned(), "what was saved is read back");
    expect(!fs::exists(fs::path{store.file()}.concat(".part")),
           "the staging file is renamed away, not left");
    expect(read(store.file()).find("\"pinLibraryDock\": false") != std::string::npos,
           "the file is JSON with the setting's key");
}

void pinnedDock(const fs::path& root) {
    const fs::path file = root / "pin" / "settings.json";
    const Store store{file};
    expect(store.load().pinLibraryDock, "the dock is pinned on Library by default");
    std::string error;
    expect(store.save(unpinned(), error), "an unpinned dock saves");
    expect(!store.load().pinLibraryDock, "and is read back unpinned");
    write(file, R"({"iconSize": 9})");
    expect(store.load().pinLibraryDock, "a file from before the option keeps the default");
    write(file, R"({"pinLibraryDock": "no"})");
    expect(store.load().pinLibraryDock, "a pin that is not a boolean keeps the default");
}

void damaged(const fs::path& root) {
    const fs::path file = root / "damaged" / "settings.json";
    const Store store{file};
    write(file, "{ not json");
    expect(store.load() == Settings{}, "text that is not JSON gives the defaults");
    write(file, "[1, 2]");
    expect(store.load() == Settings{}, "JSON that is not an object gives the defaults");
    write(file, R"({"iconSize": 12, "other": true})");
    expect(store.load().iconSize == 12, "a key opensu does not know is ignored");
}

void libraryTools(const fs::path& root) {
    const fs::path file = root / "tools" / "settings.json";
    const Store store{file};
    expect(store.load().iconSize == opensu::settings::defaultIconSize, "icon size defaults to 9");
    Settings saved;
    saved.iconSize = 15;
    saved.view.sort = opensu::library::SortKey::Name;
    saved.view.filter.where = opensu::library::Where::Here;
    saved.view.installedFirst = false;
    saved.view.filter.source = "launcher:epic";
    saved.view.search = "not kept";
    saved.view.filter.hidden = true;
    saved.view.flat.toggle("library");
    saved.view.flat.toggle("folder:f1");
    saved.hidden.set(hades(), true);
    saved.home.set("console:gc", true, false);
    saved.home.set("title:hades", true, false);
    const std::string coop = saved.folders.create("Co-op").value();
    const std::string couch = saved.folders.create("Couch", coop).value();
    saved.folders.setIcon(couch, "people");
    saved.folders.add(couch, {.key = "title:hades"});
    saved.folders.take(opensu::library::favouritesId,
                       {.key = "title:celeste", .facts = {.favourite = true}});
    saved.folders.pin(couch);
    saved.versionDefaults.makeDefault("rom:x", {"rom:x", "own:1"});
    saved.portPicks.set("own:1", "Harbour");
    saved.lastPlayed.record("epic:celeste", std::chrono::system_clock::from_time_t(1700000000));
    std::string error;
    expect(store.save(saved, error), "the tools save");
    const Settings loaded = store.load();
    expect(loaded.iconSize == 15 && loaded.view.sort == opensu::library::SortKey::Name &&
               loaded.view.filter ==
                   opensu::library::GameFilter{.where = opensu::library::Where::Here,
                                               .source = "launcher:epic"} &&
               !loaded.view.installedFirst && loaded.view.flat == saved.view.flat &&
               loaded.view.flat.contains("folder:f1"),
           "icon size, sort and filters round trip");
    expect(loaded.view.search.empty() && !loaded.view.filter.hidden,
           "the search and the hidden filter are for this session only");
    expect(loaded.hidden == saved.hidden && loaded.lastPlayed == saved.lastPlayed,
           "hidden games and play history round trip");
    expect(loaded.home == saved.home && loaded.home.entries().size() == 2,
           "what the player added to Home and took off it round trips");
    expect(loaded.folders == saved.folders && loaded.folders.path(couch) == "Co-op / Couch" &&
               loaded.folders.holds(couch, {.key = "title:hades"}) &&
               loaded.folders.tabs().size() == 2 &&
               loaded.folders.find(opensu::library::favouritesId)->removed.size() == 1,
           "the player's folders round trip, nested, with their icons, games, tabs and the "
           "favourites taken out");
    expect(loaded.versionDefaults == saved.versionDefaults &&
               loaded.versionDefaults.ids().contains("rom:x"),
           "the default versions round trip");
    expect(loaded.portPicks == saved.portPicks && *loaded.portPicks.of("own:1") == "Harbour",
           "and which game a port is");

    write(
        file,
        R"({"iconSize": 99, "sort": "bogus", "hidden": [1, "id:a"], "lastPlayed": {"x": "y", "z": 5}, "home": {"id:a": "pinned"}, "folders": [{"name": "no id"}]})");
    const Settings damagedTools = store.load();
    expect(damagedTools.iconSize == opensu::settings::defaultIconSize,
           "an icon size out of range keeps the default");
    expect(damagedTools.view.sort == opensu::library::SortKey::Recent, "an unknown sort too");
    expect(damagedTools.hidden.keys().empty(), "a hidden list with a non-string hides nothing");
    expect(damagedTools.lastPlayed.entries().empty(),
           "a play time that is not a number is dropped");
    expect(damagedTools.home.entries().empty(), "a Home choice that is not one keeps the default");
    expect(damagedTools.folders == opensu::library::PlayerFolders{},
           "a folder without an id keeps none but Favourites");
}

void formerCopyChoices(const fs::path& root) {
    const fs::path file = root / "copies" / "settings.json";
    fs::create_directories(file.parent_path());
    write(file, R"({"iconSize": 15, "copies": {"title:hades": "epic", "title:a": 5}})");
    const Store store{file};
    const Settings loaded = store.load();
    expect(loaded.iconSize == 15, "a file with the former copy choices loads");
    std::string error;
    expect(store.save(loaded, error), "and saves");
    std::ifstream saved{file};
    const std::string text{std::istreambuf_iterator<char>{saved}, {}};
    expect(text.find("copies") == std::string::npos, "without them");
}

// The filters were three settings, and a folder's a rule of one value.
void theFormerFilters(const fs::path& root) {
    const fs::path file = root / "filters" / "settings.json";
    fs::create_directories(file.parent_path());
    const Store store{file};
    write(
        file,
        R"({"installedOnly": true, "source": "launcher:gog", "folders": [{"id": "f1", "name": "Co-op", "rule": "tag:3841"}]})");
    const Settings loaded = store.load();
    expect(loaded.view.filter == opensu::library::GameFilter{.where = opensu::library::Where::Here,
                                                             .source = "launcher:gog"},
           "the former filters stay in force");
    expect(loaded.folders.find("f1") != nullptr && loaded.folders.find("f1")->filter.tag == 3841,
           "and an automatic folder goes on filling itself");
}

// Library's layouts went (plan 494); a file that names one loads as if it did not.
void aFormerLibraryLayout(const fs::path& root) {
    const fs::path file = root / "layouts" / "settings.json";
    const Store store{file};
    for (const std::string former : {"xmb", "carousel"}) {
        write(file, R"({"iconSize": 15, "libraryMode": ")" + former + "\"}");
        const Settings loaded = store.load();
        expect(loaded.iconSize == 15, "a file that names a former Library layout loads");
        std::string error;
        expect(store.save(loaded, error), "and saves");
        expect(read(file).find("libraryMode") == std::string::npos, "without it");
    }
}

void unwritable(const fs::path& root) {
    const fs::path blocker = root / "blocker";
    write(blocker, "a file where a directory should be");
    const Store store{blocker / "settings.json"};
    std::string error;
    expect(!store.save(unpinned(), error) && !error.empty(), "a save that cannot happen says why");
    expect(read(blocker) == "a file where a directory should be", "and leaves what was there");
}

void installAndSources(const fs::path& root) {
    const fs::path file = root / "sources" / "settings.json";
    const Store store{file};
    const Settings fresh = store.load();
    expect(fresh.interfaceVolume == 100 && !fresh.homeMode && fresh.romFolders.empty() &&
               fresh.steamRoots.empty() &&
               fresh.installFolders == opensu::settings::InstallFolders{},
           "sounds are on and nothing else is set by default");
    Settings saved;
    saved.interfaceVolume = 35;
    saved.homeMode = opensu::config::HomeMode::Pages;
    saved.romFolders = {"/mnt/roms", "/home/p/Roms"};
    saved.findRomFolders = false;
    saved.steamRoots = {"/mnt/steam"};
    saved.installFolders.setDefault("/mnt/games");
    saved.installFolders.setStore(opensu::library::Source::Gog, "/mnt/gog");
    std::string error;
    expect(store.save(saved, error), "the sources save");
    expect(store.load() == saved, "sounds, scroll mode, folders and install folders round trip");
    std::ofstream{root / "switch.json"} << R"({"uiSounds": false})";
    expect(Store{root / "switch.json"}.load().interfaceVolume == 0,
           "sounds turned off before they had a volume stay off");
    expect(read(file).find("\"epic\": \"") == std::string::npos,
           "a store that follows the default writes no folder");

    write(file, R"({"homeMode": "carousel", "romFolders": [1], "installFolders": {"steam": 4}})");
    const Settings damagedSources = store.load();
    expect(!damagedSources.homeMode && damagedSources.romFolders.empty() &&
               damagedSources.installFolders == opensu::settings::InstallFolders{},
           "damaged source settings fall back to nothing set");
}

void scaleAndShortcuts(const fs::path& root) {
    using namespace opensu::input;
    const fs::path file = root / "shortcuts" / "settings.json";
    const Store store{file};
    expect(store.load().uiScale == opensu::settings::defaultUiScale &&
               store.load().shortcuts.keys.empty() && !store.load().portrait,
           "the scale is 100%, the shell is landscape and the shortcuts are the shipped ones by "
           "default");
    Settings saved;
    saved.uiScale = 125;
    saved.portrait = true;
    Shortcuts table;
    expect(table.addKey(Action::VolumeMute, Combo{keys::F9}).empty(), "a key added");
    table.removeKey(Action::Confirm, Combo{keys::Space});
    expect(table
               .addChord(Action::VolumeUp,
                         PadChord{opensu::gamepad::Button::R2, opensu::gamepad::Button::Up})
               .empty(),
           "a chord added");
    table.removeChord(Action::VolumeMute,
                      PadChord{opensu::gamepad::Button::Guide, opensu::gamepad::Button::Left});
    saved.shortcuts = table.overrides();
    std::string error;
    expect(store.save(saved, error), "saved");
    const Settings loaded = store.load();
    expect(loaded == saved && loaded.shortcuts == table.overrides(),
           "scale, orientation and shortcuts round trip");

    write(file, R"({"uiScale": 400, "shortcuts": {"keys": {"quit": [{"key": 81}],
        "nothing": [{"key": 65}], "volumeUp": [{"key": 69}, {"key": )" +
                    std::to_string(keys::F9) + R"(}], "volumeDown": 7},
        "pads": {"volumeUp": [["a", "nothing"], ["r2", "up"]], "volumeMute": [["r2"]]}}})");
    const Settings damagedFile = store.load();
    expect(damagedFile.uiScale == opensu::settings::defaultUiScale,
           "an out-of-range scale is dropped");
    using opensu::gamepad::Button;
    expect(damagedFile.shortcuts ==
               ShortcutOverrides{{{Action::VolumeUp, {Combo{keys::F9}}}},
                                 {{Action::VolumeUp, {PadChord{Button::R2, Button::Up}}},
                                  {Action::VolumeMute, {}}},
                                 {}},
           "an unknown action (Quit, which " OPENSU_DISPLAY_NAME
           " no longer has), a list that is not one, a "
           "clash and a bad chord are each dropped, the rest of a list kept");

    write(file, R"({"shortcuts": 3})");
    expect(store.load().shortcuts == ShortcutOverrides{}, "a damaged table keeps the shipped one");
    write(file, R"({"shortcuts": {"chordButton": "select"}})");
    expect(store.load().shortcuts.chordButton == Button::Select, "the chord button is read");
    write(file, R"({"shortcuts": {"chordButton": "none"}})");
    expect(store.load().shortcuts.chordButton == Button::None, "none is no chord button");
    write(file, R"({"shortcuts": {"chordButton": "quickmenu"}})");
    expect(store.load().shortcuts.chordButton == Button::QuickMenu, "quick settings may be it");
    write(file, R"({"shortcuts": {"pads": {"devices": [["guide", "a"]]}}})");
    expect(store.load().shortcuts.pads.empty(),
           "Guide + A is Quick settings' where chords are on Guide");
    const Store ally{file, Button::QuickMenu};
    expect(ally.load().shortcuts.pads.at(Action::Devices) ==
               std::vector<PadChord>{{Button::Guide, Button::A}},
           "and free on a ROG Ally");
    write(file,
          R"({"shortcuts": {"gestures": {"holdGuide": "swapScreens", "doubleTapGuide": "confirm",
        "doubleTapQuickMenu": "home", "wave": "home"}}})");
    expect(
        store.load().shortcuts.gestures ==
            std::map<Gesture, std::optional<Action>>{{Gesture::HoldGuide, Action::SwapScreens},
                                                     {Gesture::DoubleTapQuickMenu, Action::Home}},
        "the gestures are read, one that cannot be left as shipped");
    Settings gestured = store.load();
    expect(store.save(gestured, error) && store.load().shortcuts == gestured.shortcuts,
           "and saved");
    write(file, R"({"shortcuts": {"chordButton": "a"}})");
    expect(!store.load().shortcuts.chordButton, "a button chords cannot start from is dropped");
    Settings picked;
    picked.shortcuts.chordButton = Button::L4;
    expect(store.save(picked, error) && store.load().shortcuts.chordButton == Button::L4,
           "and saved");
}

void wineChoices(const fs::path& root) {
    const Store store{root / "wine" / "settings.json"};
    expect(store.load().wineRunner.empty() && store.load().ownWinePrefixes.ids().empty(),
           "by default the first runner found and one shared prefix");
    Settings saved;
    saved.wineRunner = "/opt/proton/files/bin/wine";
    saved.ownWinePrefixes.set("gog:1", true);
    saved.throughFumarole.insert("steam:521890");
    std::string error;
    expect(store.save(saved, error), "the Wine choices are saved");
    expect(store.load() == saved, "the runner, the prefixes and the copies read back");
    write(store.file(), R"({"wineRunner": 3, "ownWinePrefix": "gog:1"})");
    expect(store.load().wineRunner.empty() && store.load().ownWinePrefixes.ids().empty(),
           "damaged Wine choices take the defaults");
}

void screenSinks(const fs::path& root) {
    const Store store{root / "screens" / "settings.json"};
    expect(store.load().screenSinks.empty(), "every screen follows its own sound by default");
    Settings saved;
    saved.screenSinks["VES:3700:16843009"] = "alsa_output.pci-0000_09_00.6.analog-stereo";
    std::string error;
    expect(store.save(saved, error), "a screen's sink is saved");
    expect(store.load() == saved, "and reads back by the screen's identity");
    write(store.file(), R"({"screenSinks": {"VES:3700:16843009": 3}})");
    expect(store.load().screenSinks.empty(), "a damaged choice follows the screen");
}

void nightLight(const fs::path& root) {
    using opensu::settings::NightLightChoice;
    const Store store{root / "night" / "settings.json"};
    expect(store.load().nightLight == NightLightChoice::Desktop,
           "the night light follows the desktop by default");
    for (const NightLightChoice choice : opensu::settings::allNightLightChoices) {
        Settings saved;
        saved.nightLight = choice;
        std::string error;
        expect(store.save(saved, error), "the night light choice is saved");
        expect(store.load().nightLight == choice, "each night light choice reads back");
    }
    expect(read(store.file()).find("\"nightLight\": \"on\"") != std::string::npos,
           "the choice is kept by its spelling");
    write(store.file(), R"({"nightLight": "dim"})");
    expect(store.load().nightLight == NightLightChoice::Desktop,
           "an unknown night light choice follows the desktop");
}

void padCalibrations(const fs::path& root) {
    const Store store{root / "calibrations" / "settings.json"};
    expect(store.load().padCalibrations.empty(), "no pad is calibrated by default");
    Settings saved;
    saved.padOrder = {{.key = "Pro Controller 98:b6", .id = "/dev/input/event9"},
                      {.key = "Microsoft X-Box 360 pad", .id = "/dev/input/event4"}};
    saved.padVibration = {{"Pro Controller 98:b6", 40}};
    saved.padCalibrations["Microsoft X-Box 360 pad"].axes[3] = {-25220, 2700, 31862};
    saved.padCalibrations["Microsoft X-Box 360 pad"].axes[5] = {0, 0, 221};
    saved.padCalibrations["Microsoft X-Box 360 pad"].triggerPullX = -0.28f;
    saved.padCalibrations["Microsoft X-Box 360 pad"].gates[1] =
        opensu::gamepad::StickGate(opensu::gamepad::gateDirections, 0.93f);
    saved.padCalibrations["Microsoft X-Box 360 pad"].gates[1][16] = 0.81f;
    saved.padCalibrations["Microsoft X-Box 360 pad"].gyroRest = {512, -30, 0};
    std::string error;
    expect(store.save(saved, error), "the calibrations are saved");
    expect(store.load().padCalibrations == saved.padCalibrations, "and read back");
    expect(store.load().padVibration == saved.padVibration, "a pad's vibration too");
    expect(store.load().padOrder == saved.padOrder, "the pads' order is kept too");
    write(
        store.file(),
        R"({"padCalibrations": {"pad": {"3": [1, 2], "9": [0, 0, 1], "5": [0, 0, 200], "triggerPull": 4, "leftGate": [1, 2]}}})");
    const Settings partial = store.load();
    expect(partial.padCalibrations.at("pad").axes.size() == 1 &&
               partial.padCalibrations.at("pad").axes.at(5).high == 200 &&
               !partial.padCalibrations.at("pad").triggerPullX &&
               partial.padCalibrations.at("pad").gates[0].empty(),
           "a damaged axis, pull or gate is dropped and the rest kept");
}

void gameColours(const fs::path& root) {
    const Store store{root / "colours" / "settings.json"};
    expect(store.load().gameColours, "the screen takes the games' colours by default");
    Settings saved;
    saved.gameColours = false;
    std::string error;
    expect(store.save(saved, error) && !store.load().gameColours, "turned off, it stays off");
}

void coverBehind(const fs::path& root) {
    using opensu::config::CoverBehind;
    const fs::path file = root / "behind" / "settings.json";
    const Store store{file};
    expect(store.load().coverBehind == CoverBehind::Plain, "nothing behind covers by default");
    Settings saved;
    saved.coverBehind = CoverBehind::Blurred;
    std::string error;
    expect(store.save(saved, error) && store.load().coverBehind == CoverBehind::Blurred,
           "the blurred cover is kept");
    write(file, R"({"coverBehind": "mirror"})");
    expect(store.load().coverBehind == CoverBehind::Plain, "an unknown one leaves them plain");
}

void interfaceStyle(const fs::path& root) {
    using opensu::config::InterfaceStyle;
    const fs::path file = root / "style" / "settings.json";
    const Store store{file};
    expect(store.load().interfaceStyles.empty(), "each theme is in its own style by default");
    Settings saved;
    std::string error;
    saved.interfaceStyles = {{"backlit", InterfaceStyle::Wall},
                             {"user/mine", InterfaceStyle::Tiles}};
    expect(store.save(saved, error) && store.load().interfaceStyles == saved.interfaceStyles,
           "the style picked for each theme is kept");
    using opensu::library::SortKey;
    expect(store.load().listSort == SortKey::Name, "Split's list stands by name");
    saved.listSort = SortKey::Store;
    expect(store.save(saved, error) && store.load().listSort == SortKey::Store &&
               store.load().view.sort == SortKey::Recent,
           "and keeps its own sort beside the shared one");
    write(file, R"({"interfaceStyles": {"backlit": "cinema", "glass": "split"}})");
    expect(store.load().interfaceStyles ==
               std::map<std::string, InterfaceStyle>{{"glass", InterfaceStyle::Split}},
           "an unknown one is the theme's own");
    write(file, R"({"interfaceStyle": "wall"})");
    expect(store.load().formerStyle == InterfaceStyle::Wall, "the one style kept before is read");
    write(file, R"({"interfaceStyle": "iisu"})");
    expect(!store.load().formerStyle, "but not the tiles' old name, written unpicked");
}

void interfaceSounds(const fs::path& root) {
    using opensu::settings::SoundSet;
    const Store store{root / "sounds" / "settings.json"};
    expect(!store.load().interfaceSounds && !store.load().menuMusic,
           "the theme's sounds and no menu music by default");
    Settings saved;
    std::string error;
    expect(store.save(saved, error) &&
               read(store.file()).find("interfaceSounds") == std::string::npos,
           "the theme's sounds are saved as no choice");
    saved.interfaceSounds = SoundSet::Glass;
    saved.menuMusic = true;
    expect(store.save(saved, error), "the sound choice is saved");
    expect(store.load().interfaceSounds == SoundSet::Glass && store.load().menuMusic,
           "Glass and the menu music read back");
    expect(read(store.file()).find("\"interfaceSounds\": \"glass\"") != std::string::npos,
           "the choice is kept by its spelling");
    saved.interfaceSounds = SoundSet::Iisu;
    expect(store.save(saved, error) && store.load().interfaceSounds == SoundSet::Iisu,
           "iiSU's sounds read back");
    write(store.file(), R"({"interfaceSounds": "opensu"})");
    expect(store.load().interfaceSounds == SoundSet::Marimba,
           "an older file's own sounds, named opensu, are Marimba");
    write(store.file(), R"({"interfaceSounds": "loud", "consoleTheme": "photos"})");
    expect(!store.load().interfaceSounds && store.load().consoleTheme == "photos",
           "an unknown sound choice plays the theme's and leaves the console art theme alone");
}

void resolution() {
    opensu::config::Config env;
    env.homeMode = opensu::config::HomeMode::Pages;
    env.romRoots = {"/env/roms"};
    env.steamRoots = {"/env/steam"};
    const opensu::config::Config untouched = opensu::settings::resolved(env, Settings{});
    expect(untouched.homeMode == opensu::config::HomeMode::Pages &&
               untouched.romRoots == env.romRoots && untouched.steamRoots == env.steamRoots,
           "with nothing set, the environment's values stand");
    Settings chosen;
    chosen.homeMode = opensu::config::HomeMode::Standard;
    chosen.romFolders = {"/set/roms"};
    const opensu::config::Config over = opensu::settings::resolved(env, chosen);
    expect(over.homeMode == opensu::config::HomeMode::Standard &&
               over.romRoots == chosen.romFolders && over.steamRoots == env.steamRoots,
           "what the player set wins over the environment, field by field");
    expect(untouched.findRomRoots, "ROM folders are looked for until the player says otherwise");
    Settings emptied;
    emptied.romFolders = {"/set/a", "/set/b"};
    emptied.removeRomFolder("/absent");
    emptied.removeRomFolder("/set/a");
    expect(emptied.romFolders == std::vector<std::filesystem::path>{"/set/b"} &&
               emptied.findRomFolders,
           "one of several folders goes; the rest stand");
    emptied.removeRomFolder("/set/b");
    expect(!opensu::settings::resolved(opensu::config::Config{}, emptied).findRomRoots,
           "the last one gone, none are looked for");
    emptied.gameFolders = {"/games/a", "/games/b"};
    emptied.removeGameFolder("/games/a");
    expect(emptied.gameFolders == std::vector<std::filesystem::path>{"/games/b"},
           "one of several game folders goes; the rest stand");
    emptied.saveShareFolder = "/share";
    emptied.installFolders.setStore(opensu::library::Source::Gog, "/gog");
    expect(emptied.namesFolder("/share") && emptied.namesFolder("/gog") &&
               !emptied.namesFolder("/set/b"),
           "a folder is named by whatever setting keeps it");
}

void offeredScale() {
    using opensu::settings::offeredUiScale;
    expect(offeredUiScale(100) == 100 && offeredUiScale(105) == 105, "a size on a step stays");
    expect(offeredUiScale(103) == 105 && offeredUiScale(101) == 100, "between steps, the nearest");
    expect(offeredUiScale(400) == opensu::settings::maxUiScale &&
               offeredUiScale(10) == opensu::settings::minUiScale,
           "past either end, that end");
}

/// Integration choices: all off with no file, kept as chosen, a damaged entry all off.
void integrationChoices(const fs::path& root) {
    const Store store{root / "integrations" / "settings.json"};
    expect(store.load().integrations == opensu::settings::IntegrationChoices{},
           "no file has every integration off");
    Settings chosen;
    chosen.integrations =
        opensu::settings::IntegrationChoices{.steam = true,
                                             .steamMode = opensu::settings::SteamMode::Isolated,
                                             .steamPads = opensu::settings::SteamPads::All,
                                             .epic = false,
                                             .gog = true,
                                             .emulators = false,
                                             .plugins = true};
    std::string error;
    expect(store.save(chosen, error), "choices save");
    expect(store.load().integrations == chosen.integrations, "choices read back");
    expect(read(store.file()).find("\"steamMode\": \"isolated\"") != std::string::npos &&
               read(store.file()).find("\"steamPads\": \"all\"") != std::string::npos,
           "the mode and Isolated's controllers are kept by name");

    write(store.file(), R"({"integrations": "everything"})");
    expect(store.load().integrations == opensu::settings::IntegrationChoices{},
           "a damaged entry leaves every integration off");
    write(store.file(), R"({"integrations": {"steam": true, "steamMode": "sandboxed"}})");
    const auto odd = store.load().integrations;
    expect(odd.steam && !odd.steamMode, "an unknown mode takes the default");
    write(store.file(), R"({"integrations": {"steam": true, "steamKind": "fumarole"}})");
    expect(store.load().integrations.steamKind == opensu::settings::SteamKind::Fumarole,
           "fumarole is kept by name");
}

void interfaceSizeMultiplies(const fs::path& root) {
    using opensu::settings::uiScaleFactor;
    const fs::path file = root / "uiscale" / "settings.json";
    const Store store{file};
    expect(uiScaleFactor(100) == 1.0f && uiScaleFactor(150) == 1.5f,
           "the interface size multiplies the display's scale, by 1 at 100%");
    write(file, R"({"uiScale": 80})");
    expect(store.load().uiScale == 80, "a saved size is read as it is");
}

void patched() {
    Settings settings;
    std::string error;
    expect(opensu::settings::patch(settings, R"({"uiScale": 140, "iconSize": 7})", error) &&
               settings.uiScale == 140 && settings.iconSize == 7,
           "a patch sets the keys it names");
    expect(opensu::settings::toText(settings).find("\"uiScale\":140") != std::string::npos,
           "toText writes them as the file does");
    expect(!opensu::settings::patch(settings, R"({"uiScale": 400})", error) &&
               settings.uiScale == 140 && error.find("uiScale") != std::string::npos,
           "a value the file would refuse is refused, and nothing changes");
    expect(!opensu::settings::patch(settings, R"({"noSuchSetting": 1, "iconSize": 5})", error) &&
               settings.iconSize == 7,
           "an unknown key is refused with the rest of its patch");
    expect(!opensu::settings::patch(settings, "[1]", error), "a patch is an object");
    expect(opensu::settings::patch(settings, R"({"integrations": {"lan": true}})", error) &&
               settings.integrations.lan,
           "a nested key is set without naming its siblings");
    expect(!opensu::settings::patch(settings, R"({"integrations": {"noSuchIntegration": true}})",
                                    error),
           "an unknown nested key is refused");
    expect(opensu::settings::patch(settings, R"({"uiScale": null, "integrations": {"lan": null}})",
                                   error) &&
               settings.uiScale == Settings{}.uiScale &&
               settings.integrations.lan == Settings{}.integrations.lan && settings.iconSize == 7,
           "null restores a key's default, nested too, and leaves the rest");
}

} // namespace

int main() try {
    offeredScale();
    patched();
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "settings";
    fs::remove_all(root);
    defaults(root);
    roundTrip(root);
    pinnedDock(root);
    damaged(root);
    libraryTools(root);
    installAndSources(root);
    scaleAndShortcuts(root);
    interfaceSizeMultiplies(root);
    wineChoices(root);
    screenSinks(root);
    nightLight(root);
    padCalibrations(root);
    gameColours(root);
    interfaceStyle(root);
    coverBehind(root);
    interfaceSounds(root);
    formerCopyChoices(root);
    theFormerFilters(root);
    aFormerLibraryLayout(root);
    integrationChoices(root);
    resolution();
    unwritable(root);
    fs::remove_all(root);
    std::printf("settings: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
