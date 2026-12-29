// The search, context menu and options controllers, with the real preferences on a scratch file
// and a silent sound player: the menu's entries per tile and their routing through the interface
// toolkit, hide persistence, Uninstall asking first, icon size and filters.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "audio/sdl_sound_player.hpp"
#include "context_menu_controller.hpp"
#include "folder_controller.hpp"
#include "keyboard_pad.hpp"
#include "preferences.hpp"
#include "search_controller.hpp"
#include "search_screen.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"
#include "ui/icon_catalogue.hpp"
#include "ui/interface_input.hpp"
#include "ui/screen_images.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using app::ContextMenuController;
using app::Preferences;
using app::SearchController;
using gamepad::Button;
using gpu2d::ui::Action;
using test::expect;

library::Game hades() {
    library::Game game;
    game.id = "steam:1";
    game.title = "Hades";
    game.installed = true;
    return game;
}

struct Rig {
    explicit Rig(const fs::path& file)
        : preferences{settings::Store{file}, [this](const std::string& why) {
                          failures.push_back(why);
                      }} {
    }

    audio::SdlSoundPlayer sounds;
    std::vector<std::string> failures;
    Preferences preferences;
    gpu2d::ImageLoader loader;
    ui::IconAtlas icons{{}, loader};
    ui::ScreenImages images{loader, icons};
};

std::vector<std::string> idsOf(const std::vector<ui::SettingsRow>& rows) {
    std::vector<std::string> ids;
    ids.reserve(rows.size());
    for (const ui::SettingsRow& row : rows) {
        ids.push_back(row.id);
    }
    return ids;
}

std::vector<std::string> ids(std::initializer_list<std::string_view> names) {
    return {names.begin(), names.end()};
}

void menuEntriesFollowTheTile() {
    library::Game installed;
    installed.installed = true;
    const library::Game missing;
    expect(idsOf(app::contextEntriesFor(installed, false, std::nullopt)) ==
               ids({app::menuLaunchId, app::menuDetailsId, app::menuFavouriteId,
                    app::menuAddFolderId, app::menuHideId, app::menuUninstallId}),
           "an installed store game launches, shows details, hides and uninstalls");
    expect(idsOf(app::contextEntriesFor(missing, false, std::nullopt)) ==
               ids({app::menuInstallId, app::menuDetailsId, app::menuFavouriteId,
                    app::menuAddFolderId, app::menuHideId}),
           "a missing game installs and has nothing to uninstall");
    expect(idsOf(app::contextEntriesFor(installed, true, std::nullopt)) ==
               ids({app::menuLaunchId, app::menuDetailsId, app::menuFavouriteId,
                    app::menuAddFolderId, app::menuUnhideId, app::menuUninstallId}),
           "a hidden game unhides");
    library::Game rom;
    rom.source = library::Source::Rom;
    rom.installed = true;
    expect(idsOf(app::contextEntriesFor(rom, false, std::nullopt)) ==
               ids({app::menuLaunchId, app::menuDetailsId, app::menuFavouriteId,
                    app::menuAddFolderId, app::menuHideId}),
           "a ROM is never uninstalled");
    library::Game port;
    port.id = "own:30";
    port.source = library::Source::Own;
    port.installed = true;
    port.portName = "Country-Box";
    rom.sourceId = "switch";
    const std::vector<ui::SettingsRow> plays =
        app::contextEntriesFor(rom, false, std::nullopt, false, {}, {rom, port});
    expect(plays[0].id == app::menuLaunchId && plays[0].label != "Launch" &&
               plays[1].id == std::string{app::menuLaunchId} + ":own:30" &&
               plays[1].label == "Play (Country-Box)",
           "a port beside a ROM is a Play of its own, and each says what it plays on");
    library::Game desk;
    desk.id = "lan:desk:steam:1";
    desk.source = library::Source::Remote;
    desk.hostName = "Desk";
    desk.hostOnline = true;
    desk.remote.platform = "Steam";
    const std::vector<ui::SettingsRow> all =
        app::contextEntriesFor(installed, false, std::nullopt, false, {}, {installed, rom, desk});
    expect(all[1].id == std::string{app::menuLaunchId} + ":" + rom.id &&
               all[2].label == "Play on Desk: Steam" && all[2].streams,
           "every version here, and one another " OPENSU_DISPLAY_NAME " can stream, has its Play");
    expect(idsOf(app::contextEntriesFor(library::Console{}, false, std::nullopt)) ==
               ids({app::menuOpenId, app::menuConfigureId, app::menuRefreshId}),
           "a console opens and is configured");
    expect(idsOf(app::contextEntriesFor(library::Launcher{library::Source::Gog, 3, true, false},
                                        false, std::nullopt)) ==
               ids({app::menuOpenId, app::menuConfigureId, app::menuRefreshId}),
           "a ready store does not");
    expect(idsOf(app::contextEntriesFor(library::Launcher{library::Source::Steam, 0, false, false},
                                        false, std::nullopt)) ==
               ids({app::menuOpenId, app::menuConfigureId, app::menuRefreshId}),
           "Steam has no sign-in of its own");
    expect(idsOf(app::contextEntriesFor(library::Launcher{library::Source::Steam, 3, true, false},
                                        false, false, true)) ==
               ids({app::menuOpenId, app::menuConfigureId, app::menuAddHomeId, app::menuRefreshId,
                    app::menuRemoveId}),
           "a store that is on can be put on Home and removed, Remove last");
    expect(idsOf(app::contextEntriesFor(library::Place{}, false, std::nullopt)) ==
               ids({app::menuOpenId, app::menuRefreshId}),
           "Giveaways has nothing to configure");
    expect(
        idsOf(app::contextEntriesFor(installed, false, true)) ==
            ids({app::menuLaunchId, app::menuDetailsId, app::menuFavouriteId, app::menuAddFolderId,
                 app::menuRemoveHomeId, app::menuHideId, app::menuUninstallId}),
        "a game on Home can be removed from it");
    expect(idsOf(app::contextEntriesFor(rom, false, false)) ==
               ids({app::menuLaunchId, app::menuDetailsId, app::menuFavouriteId,
                    app::menuAddFolderId, app::menuAddHomeId, app::menuHideId}),
           "a ROM off Home can be added to it");
    expect(idsOf(app::contextEntriesFor(library::Console{}, false, false)) ==
               ids({app::menuOpenId, app::menuConfigureId, app::menuAddHomeId, app::menuRefreshId}),
           "a console can be added to Home");
    library::Game remote = hades();
    remote.source = library::Source::Remote;
    remote.remote.source = "steam";
    const std::vector<ui::SettingsRow> streamed = app::contextEntriesFor(remote, false, false);
    expect(streamed.front().id == app::menuLaunchId && streamed.front().streams,
           "another " OPENSU_DISPLAY_NAME "'s game launches as a stream, and its entry says so");
    expect(streamed.front().runner && streamed.front().runner->remote,
           "its Launch shows what runs it there");
    expect(!app::contextEntriesFor(installed, false, false).front().streams,
           "a game here does not stream");
}

void hidingPersistsAndMenuRoutes(const fs::path& root) {
    const fs::path file = root / "menu" / "settings.json";
    Rig rig{file};
    test::InterfaceRig ui;
    library::ShelfItem focus = hades();
    bool noFocus = false;
    std::vector<std::string> log;
    std::string refusal;
    app::UninstallPrompt uninstall{
        {.plan =
             [&](const library::Game&) {
                 return app::Removal{.refusal = refusal, .what = "Steam uninstalls the Steam copy"};
             },
         .start =
             [&](const library::Game& game) {
                 log.push_back("uninstall " + game.id);
                 return std::string{};
             },
         .say =
             [&](const std::string& text, bool error) {
                 log.push_back((error ? "refused " : "said ") + text);
             }}};
    app::UpdateRequest update{{.start =
                                   [&](const library::Game& game) {
                                       log.push_back("update " + game.id);
                                       return std::string{};
                                   },
                               .say =
                                   [&](const std::string& text, bool error) {
                                       log.push_back((error ? "refused " : "said ") + text);
                                   },
                               .verify =
                                   [&](const library::Game& game) {
                                       log.push_back("verify " + game.id);
                                       return std::string{};
                                   },
                               .underWay =
                                   [](const library::Game&) {
                                       return false;
                                   },
                               .openDownloads =
                                   [](const library::Game&) {
                                   }}};
    const ui::Chrome chrome{.width = 1280.0f};
    ui::OnScreenKeyboard keyboard;
    ui::TouchKeyboard touchKeyboard;
    const input::LastDevice device;
    app::KeyboardPad pad{keyboard, touchKeyboard, ui.navigator, device, rig.sounds};
    app::FolderController folders{{.navigator = ui.navigator,
                                   .chrome = chrome,
                                   .images = rig.images,
                                   .keyboard = pad,
                                   .sounds = rig.sounds,
                                   .preferences = rig.preferences},
                                  {.slotOf =
                                       [](const library::Game& game) {
                                           return library::GameSlot{.key = "id:" + game.id};
                                       },
                                   .show =
                                       [&](const std::string& id, const std::string& gameId) {
                                           log.push_back("show " + id + " " + gameId);
                                       },
                                   .say =
                                       [&](const std::string& text, bool error) {
                                           log.push_back((error ? "refused " : "said ") + text);
                                       },
                                   .tags = {}}};
    std::vector<library::Game> versions;
    ContextMenuController controller{
        ui.navigator,
        rig.images,
        rig.sounds,
        {rig.preferences, uninstall, update, folders},
        {.focused = [&]() -> const library::ShelfItem* {
             return noFocus ? nullptr : &focus;
         },
         .launch =
             [&] {
                 log.emplace_back("launch");
             },
         .details =
             [&] {
                 log.emplace_back("details");
             },
         .setHidden =
             [&](const library::Game& game, bool hidden) {
                 rig.preferences.values().hidden.set(game, hidden);
                 rig.preferences.save();
                 log.emplace_back(hidden ? "hide" : "unhide");
             },
         .onHome =
             [](const library::ShelfItem&) {
                 return std::optional<bool>{};
             },
         .setOnHome =
             [&](const library::ShelfItem&, bool on) {
                 log.emplace_back(on ? "add home" : "remove home");
             },
         .open =
             [&](const library::Folder&) {
                 log.emplace_back("open");
             },
         .refresh =
             [&] {
                 log.emplace_back("refresh");
             },
         .configure =
             [&](const library::Folder& folder) {
                 log.push_back("configure " + library::key(folder));
             },
         .removable =
             [](const library::Launcher& launcher) {
                 return launcher.source == library::Source::Steam;
             },
         .remove =
             [&](const library::Launcher& launcher) {
                 log.push_back("remove " + library::key(library::Folder{launcher}));
             },
         .place =
             [&](const library::Game& game) {
                 const library::PlayerFolders& made = rig.preferences.values().folders;
                 app::FolderPlace place;
                 place.filed = !made.foldersOf({.key = "id:" + game.id}).empty();
                 return place;
             },
         .copies =
             [&](const library::Game&) {
                 return versions;
             },
         .play =
             [&](const library::Game& game) {
                 log.push_back("play " + game.id);
             }}};
    const auto open = [&] {
        controller.open();
        ui.frame(1.0);
    };
    const auto press = [&](std::initializer_list<Action> actions) {
        for (const Action action : actions) {
            ui.navigator.act(action);
            ui.frame(1.0);
        }
    };
    const auto top = [&] {
        const gpu2d::ui::Screen* screen = ui.navigator.top();
        return screen == nullptr ? std::string{} : screen->id();
    };

    noFocus = true;
    open();
    expect(!controller.isOpen(), "no focused tile, no menu");
    noFocus = false;
    open();
    expect(controller.isOpen() && top() == "menu" && controller.title() == "Hades" &&
               controller.entries().size() == 6 && ui.navigator.focused() == app::menuLaunchId,
           "a game's menu, on its first entry");
    expect(controller.onGame() && std::ranges::all_of(controller.entries(),
                                                      [](const auto& row) {
                                                          return row.icon.has_value();
                                                      }),
           "every entry has its icon");
    press({Action::Back});
    expect(!controller.isOpen() && log.empty(), "B closes without acting");

    library::Game port = hades();
    port.id = "own:30";
    port.source = library::Source::Own;
    versions = {hades(), port};
    open();
    press({Action::Down, Action::Accept});
    expect(!controller.isOpen() && log == std::vector<std::string>{"play own:30"},
           "the port beside it plays from the menu");
    log.clear();
    versions.clear();

    const gpu2d::Rect window = ui.viewport;
    ui.viewport = gpu2d::Rect{0.0f, 0.0f, 917.0f, 340.0f};
    open();
    press({Action::Down, Action::Down, Action::Down, Action::Down, Action::Down});
    const gpu2d::ui::Widget* last = ui.navigator.find(ui.navigator.focused());
    expect(last != nullptr && last->frame().y >= 0.0f &&
               last->frame().bottom() <= ui.viewport.height,
           "on a screen too low for the menu its rows scroll to the last one");
    press({Action::Back});
    ui.viewport = window;

    open();
    press({Action::Down, Action::Down, Action::Down, Action::Down, Action::Accept});
    expect(log == std::vector<std::string>{"hide"} && !controller.isOpen(),
           "A runs Hide and closes");
    expect(settings::Store{file}.load().hidden.contains(hades()), "the hidden game is on disk");

    open();
    expect(controller.entries()[4].id == app::menuUnhideId, "a hidden game offers Unhide");
    press({Action::Down, Action::Down, Action::Down, Action::Down, Action::Accept});
    expect(log.back() == "unhide" && !settings::Store{file}.load().hidden.contains(hades()),
           "Unhide is kept too");

    open();
    press({Action::Accept});
    expect(log.back() == "launch", "the first entry launches an installed game");
    open();
    press({Action::Down, Action::Accept});
    expect(log.back() == "details", "the second shows details");

    log.clear();
    open();
    press({Action::Down, Action::Down, Action::Down, Action::Down, Action::Down, Action::Accept});
    expect(!controller.isOpen() && top() == "dialog" &&
               ui.navigator.top()->title() == "Uninstall Hades?" && log.empty(),
           "Uninstall asks first, naming the game, and does nothing yet");
    press({Action::Back});
    expect(ui.navigator.top() == nullptr && log.empty(), "Back keeps the game");
    open();
    press({Action::Down, Action::Down, Action::Down, Action::Down, Action::Down, Action::Accept,
           Action::Accept});
    expect(log == std::vector<std::string>{"uninstall steam:1", "said Uninstalling Hades."} &&
               ui.navigator.top() == nullptr,
           "A, A uninstalls the menu's game");
    log.clear();
    refusal = "Hades is running";
    open();
    press({Action::Down, Action::Down, Action::Down, Action::Down, Action::Down, Action::Accept});
    expect(log == std::vector<std::string>{"refused Couldn't uninstall Hades. Hades is running."} &&
               ui.navigator.top() == nullptr,
           "a refused Uninstall says why and asks nothing");

    log.clear();
    auto* updatable = std::get_if<library::Game>(&focus);
    expect(updatable != nullptr, "the menu is still over Hades");
    updatable->updateAvailable = true;
    open();
    expect(controller.entries().size() == 7 && controller.entries()[1].id == app::menuUpdateId &&
               controller.entries()[6].id == app::menuUninstallId,
           "a game with an update offers Update after Launch");
    press({Action::Down, Action::Accept});
    expect(log == std::vector<std::string>{"update steam:1", "said Updating Hades."} &&
               !controller.isOpen(),
           "Update starts the menu's game's update at once and closes the menu");

    focus = library::Launcher{library::Source::Gog, 0, true, false};
    open();
    press({Action::Down, Action::Accept});
    expect(log.back() == "configure launcher:gog", "Configure routes to where the store is set up");
    focus = library::Launcher{library::Source::Steam, 3, true, false};
    log.clear();
    open();
    expect(controller.entries().back().id == app::menuRemoveId,
           "an integration that is on is removable");
    press({Action::Down, Action::Down, Action::Down, Action::Accept});
    expect(top() == "dialog" && ui.navigator.top()->title() == "Remove Steam?" && log.empty(),
           "Remove asks first, naming the library");
    press({Action::Back});
    expect(ui.navigator.top() == nullptr && log.empty(), "Back keeps it");
    open();
    press({Action::Down, Action::Down, Action::Down, Action::Accept, Action::Accept});
    expect(log == std::vector<std::string>{"remove launcher:steam"}, "A, A removes it");
    focus = library::Console{"gc", "GameCube", 4};
    open();
    expect(controller.title() == "GameCube", "a folder's menu is titled with its name");
    press({Action::Accept});
    expect(log.back() == "open", "a console's Open opens its folder");
    expect(rig.failures.empty(), "nothing failed to save");
}

void foldersFromTheMenu(const fs::path& root) {
    Rig rig{root / "folders" / "settings.json"};
    test::InterfaceRig ui;
    const ui::Chrome chrome{.width = 1280.0f};
    ui::OnScreenKeyboard keyboard;
    ui::TouchKeyboard touchKeyboard;
    const input::LastDevice device;
    app::KeyboardPad pad{keyboard, touchKeyboard, ui.navigator, device, rig.sounds};
    std::vector<std::string> log;
    app::FolderController folders{{.navigator = ui.navigator,
                                   .chrome = chrome,
                                   .images = rig.images,
                                   .keyboard = pad,
                                   .sounds = rig.sounds,
                                   .preferences = rig.preferences},
                                  {.slotOf =
                                       [](const library::Game& game) {
                                           return library::GameSlot{.key = "id:" + game.id};
                                       },
                                   .show =
                                       [&](const std::string& id, const std::string& gameId) {
                                           log.push_back("show " + id + " " + gameId);
                                       },
                                   .say =
                                       [&](const std::string& text, bool error) {
                                           log.push_back((error ? "refused " : "said ") + text);
                                       },
                                   .tags =
                                       [] {
                                           return std::vector<library::TagCount>{
                                               {.tag = 3841, .name = "Local Co-Op", .games = 14},
                                               {.tag = 1662, .name = "Survival", .games = 3}};
                                       }}};
    library::PlayerFolders& made = rig.preferences.values().folders;
    const std::string coop = made.create("Co-op").value();
    const std::string couch = made.create("Couch", coop).value();
    const library::Game game = hades();
    const library::GameSlot steam1{.key = "id:steam:1"};

    folders.addToFolder(game);
    expect(ui.navigator.top() != nullptr && ui.navigator.top()->id() == "folder-add",
           "Add to folder opens its page");
    std::vector<std::string> rows = idsOf(folders.addPage().rows);
    expect(rows == ids({"folder-pick:" + coop, "folder-pick:" + couch,
                        "folder-pick:" + std::string{library::favouritesId}, "folder-new"}),
           "a tick per folder by path, then New folder");
    expect(folders.addPage().rows[1].label == "Co-op / Couch", "a nested folder reads by its path");
    folders.run("folder-pick:" + coop, 0);
    folders.run("folder-pick:" + couch, 0);
    expect(made.holds(coop, steam1) && made.holds(couch, steam1) && folders.addPage().rows[0].on &&
               folders.addPage().rows[1].on,
           "ticking puts the game in several folders, and the page shows it");
    expect(settings::Store{root / "folders" / "settings.json"}.load().folders.holds(couch, steam1),
           "each change is saved at once");
    folders.run("folder-pick:" + coop, 0);
    expect(!made.holds(coop, steam1) && made.holds(couch, steam1),
           "unticking takes it out of that folder alone");
    ui.navigator.pop();

    folders.goToFolder(game);
    expect(log.back() == "show " + couch + " steam:1", "in one folder, Go to folder opens it");
    made.add(coop, steam1);
    folders.goToFolder(game);
    expect(ui.navigator.top() != nullptr && ui.navigator.top()->id() == "folder-go" &&
               folders.goPage().rows.size() == 2,
           "in several, it lists them");
    folders.run("folder-go:" + coop, 0);
    expect(log.back() == "show " + coop + " steam:1" && ui.navigator.top() == nullptr,
           "and a pick opens that one");

    folders.move(coop);
    expect(idsOf(folders.movePage().rows) ==
               ids({"folder-move:", "folder-move:" + std::string{library::favouritesId}}),
           "a folder cannot move into its own subfolders");
    ui.navigator.pop();
    folders.move(couch);
    folders.run("folder-move:", 0);
    expect(made.find(couch)->parent.empty(), "Move to Library takes it to the top");

    folders.changeIcon(couch);
    expect(folders.iconPage().rows.size() == ui::folderIcons.size() &&
               folders.iconPage().rows.front().icon.has_value(),
           "Change icon lists every icon, drawn");
    folders.run("folder-icon:heart", 0);
    expect(made.find(couch)->icon == "heart", "and a pick sets it");

    folders.newAutoFolder();
    expect(idsOf(folders.autoPage().rows) ==
                   ids({"folder-installed", "folder-tag:3841", "folder-tag:1662"}) &&
               folders.autoPage().rows.at(1).label == "Local Co-Op (14)",
           "New automatic folder offers the installed games, then the library's tags, the most "
           "carried first");
    folders.run("folder-tag:3841", 0);
    const library::PlayerFolder* local = made.withRule(library::tagRule(3841));
    expect(local != nullptr && local->name == "Local Co-Op" && local->icon == "people" &&
               local->parent.empty() && ui.navigator.top() == nullptr,
           "a pick makes the folder of the tag, the people icon for playing together");
    expect(made.holds(local->id, library::GameSlot{.key = "id:x", .rules = {"tag:3841"}}) &&
               !made.holds(local->id, library::GameSlot{.key = "id:y", .rules = {"tag:1662"}}),
           "it holds the games carrying the tag");
    folders.newAutoFolder();
    expect(folders.autoPage().rows.at(1).value == "Made", "a tag with its folder says so");
    folders.run("folder-tag:3841", 0);
    expect(log.back() == "show " + local->id + " " && made.all().size() == 4,
           "and a pick opens it instead of making another");
    folders.newAutoFolder();
    folders.run("folder-tag:1662", 0);
    expect(made.withRule(library::tagRule(1662))->icon == library::defaultFolderIcon,
           "another tag gets the folder icon");

    folders.newAutoFolder();
    folders.run("folder-installed", 0);
    const library::PlayerFolder* here = made.withRule(library::installedRule);
    expect(here != nullptr && here->name == "Installed" && ui.navigator.top() == nullptr,
           "the installed games get a folder that fills itself");
    const std::string hereId = here->id;
    folders.newAutoFolder();
    folders.run("folder-installed", 0);
    expect(log.back() == "show " + hereId + " ", "which a second pick opens");

    folders.remove(coop);
    expect(ui.navigator.top() != nullptr && ui.navigator.top()->title() == "Delete Co-op?",
           "Delete asks first");
    ui.navigator.act(gpu2d::ui::Action::Accept);
    expect(made.find(coop) == nullptr && made.find(couch) != nullptr,
           "and deletes that folder alone");

    expect(idsOf(app::contextEntriesFor(library::FolderTile{.id = couch}, false, false)) ==
               ids({app::menuOpenId, app::menuPinTabId, app::menuRenameFolderId,
                    app::menuFolderIconId, app::menuNewInsideId, app::menuMoveFolderId,
                    app::menuAddHomeId, app::menuDeleteFolderId}),
           "a folder's menu");
    expect(idsOf(app::contextEntriesFor(
               library::FolderTile{
                   .id = std::string{library::favouritesId}, .tab = true, .builtIn = true},
               false, std::nullopt)) == ids({app::menuOpenId, app::menuUnpinTabId,
                                             app::menuFolderIconId, app::menuNewInsideId}),
           "Favourites, a tab, is never renamed, moved or deleted");
    folders.showAsTab(couch, true);
    expect(made.isTab(couch) && log.back() == "said Couch is a tab", "Show as a tab pins it");
    folders.favourite(game, true);
    expect(made.holds(library::favouritesId, steam1) &&
               log.back() == "said Hades added to Favourites",
           "Add to Favourites puts the game in Favourites");
    const app::FolderPlace inside{.openId = couch, .openName = "Couch", .filed = true};
    const std::vector<ui::SettingsRow> entries =
        app::contextEntriesFor(game, false, std::nullopt, false, inside);
    expect(idsOf(entries) == ids({app::menuLaunchId, app::menuDetailsId, app::menuFavouriteId,
                                  app::menuAddFolderId, app::menuTakeOutId, app::menuGoFolderId,
                                  app::menuHideId, app::menuUninstallId}) &&
               entries[4].label == "Remove from Couch",
           "a game inside a folder can be taken out of it and gone to");
}

void searchTypesAndCloses(const fs::path& root) {
    Rig rig{root / "search" / "settings.json"};
    test::InterfaceRig ui;
    const ui::Chrome chrome{.width = 1280.0f};
    ui::OnScreenKeyboard keyboard;
    ui::TouchKeyboard touchKeyboard;
    keyboard.setStyle(input::KeyboardStyle::Regular);
    const input::LastDevice device;
    app::KeyboardPad pad{keyboard, touchKeyboard, ui.navigator, device, rig.sounds};
    ui.navigator.setKeyboard([&pad] {
        pad.open();
    });
    std::size_t reshown = 0;
    std::vector<std::size_t> opened;
    std::string settingOpened;
    SearchController controller{
        SearchController::Parts{.navigator = ui.navigator,
                                .chrome = chrome,
                                .keyboard = pad,
                                .sounds = rig.sounds,
                                .preferences = rig.preferences},
        {.reshow =
             [&](std::size_t) {
                 ++reshown;
             },
         .results =
             [&] {
                 return std::vector<app::SearchResult>{{"Hades", "Steam"}, {"Hadean", "GOG"}};
             },
         .openTile =
             [&](std::size_t index) {
                 opened.push_back(index);
             },
         .settings =
             [](const std::string& text) {
                 return text == "hap"
                            ? std::vector<
                                  app::SearchResult>{{.title = "Haptics",
                                                      .detail = "Settings › Devices › Controllers",
                                                      .setting = true,
                                                      .category = "controllers",
                                                      .row = "haptics"}}
                            : std::vector<app::SearchResult>{};
             },
         .openSetting =
             [&](const std::string& category, const std::string& row,
                 const std::vector<std::string>& /*pages*/) {
                 settingOpened = category + "/" + row;
             }}};
    const auto frame = [&] {
        ui.frame(1.0);
        pad.follow(false);
    };
    const auto act = [&](Action action) {
        ui.navigator.act(action);
        frame();
    };
    const auto button = [&](Button pressed) {
        pad.act(pressed);
        frame();
    };

    controller.open();
    frame();
    expect(controller.isOpen() && !controller.searching() && pad.isOpen() &&
               ui.navigator.focused() == app::SearchScreen::fieldId,
           "opens on the field with nothing searched and the keyboard up");
    ui.navigator.text("ha");
    frame();
    expect(controller.searching() && rig.preferences.values().view.search == "ha",
           "typed text is the view's search");
    expect(controller.results().size() == 2 && reshown >= 2 &&
               ui.navigator.find(app::SearchScreen::resultId(1)) != nullptr,
           "results are listed as rows and the grid reshown");
    act(Action::Erase);
    expect(rig.preferences.values().view.search == "h", "Backspace narrows back");
    ui.navigator.text(" ");
    ui.navigator.text(" ");
    expect(rig.preferences.values().view.search == "h ", "a space types, but never twice");
    act(Action::Submit);
    expect(ui.navigator.focused() == app::SearchScreen::resultId(0) && !pad.isOpen(),
           "Submit goes to the first result, and the keyboard closes off the field");
    act(Action::Down);
    act(Action::Accept);
    frame();
    expect(opened == std::vector<std::size_t>{1} && !controller.isOpen(),
           "A opens the focused result and closes the card");
    expect(controller.searching(), "closing leaves the search applied");
    expect(controller.clear() && !controller.searching() && !controller.clear(),
           "B clears the search once");

    controller.open();
    frame();
    button(Button::A);
    expect(rig.preferences.values().view.search == "1", "A types the focused key");
    button(Button::B);
    expect(rig.preferences.values().view.search.empty(), "B deletes a character");
    button(Button::B);
    expect(!pad.isOpen() && !controller.isOpen(),
           "B on an empty field closes the keyboard and the card with it");
    expect(ui::interfaceActionOf(Button::Start, true) == Action::Submit &&
               ui::interfaceActionOf(Button::Start, false) == Action::Menu,
           "Start is Done on the field, the menu button elsewhere");

    controller.open();
    frame();
    ui.navigator.text("hap");
    frame();
    expect(controller.results().size() == 3 && controller.results().back().setting,
           "a setting the words name follows the tiles");
    act(Action::Submit);
    act(Action::Down);
    act(Action::Down);
    act(Action::Accept);
    frame();
    expect(settingOpened == "controllers/haptics" && !controller.isOpen() && opened.size() == 1,
           "A on it opens Settings there, not a tile");
    controller.clear();

    controller.open();
    frame();
    ui.navigator.text("x");
    act(Action::Back);
    expect(!controller.isOpen() && !pad.isOpen() && controller.searching(),
           "Escape closes, the search kept");
    controller.clear();

    // The daisy wheel: the stick's petal and the face buttons type; Done goes to the results.
    keyboard.setStyle(input::KeyboardStyle::DaisyWheel);
    controller.open();
    frame();
    pad.stick(ui::Direction::Right, true);
    button(Button::Y);
    button(Button::A);
    expect(rig.preferences.values().view.search == "jl" && controller.results().size() == 2,
           "a petal's characters are the search");
    pad.stick(ui::Direction::Right, false);
    button(Button::X);
    expect(rig.preferences.values().view.search == "j", "with no petal X deletes");
    button(Button::Left);
    ui.navigator.text("a");
    button(Button::Right);
    ui.navigator.text("b");
    expect(rig.preferences.values().view.search == "ajb" && pad.isOpen() &&
               ui.navigator.focused() == app::SearchScreen::fieldId,
           "the wheel's D-pad moves the caret, and typing goes in at it");
    button(Button::Start);
    expect(!pad.isOpen() && ui.navigator.focused() == app::SearchScreen::resultId(0),
           "Start is Done: the keyboard closes on the first result");
    act(Action::Up);
    act(Action::Accept);
    expect(pad.isOpen(), "A on the field brings the keyboard back");
    button(Button::B);
    expect(!pad.isOpen() && !controller.isOpen() && controller.searching(),
           "B with no petal closes the keyboard and the card, the search kept");
}

} // namespace

int main() try {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "library_tools";
    fs::remove_all(root);
    menuEntriesFollowTheTile();
    hidingPersistsAndMenuRoutes(root);
    foldersFromTheMenu(root);
    searchTypesAndCloses(root);
    fs::remove_all(root);
    std::printf("library_tools: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
