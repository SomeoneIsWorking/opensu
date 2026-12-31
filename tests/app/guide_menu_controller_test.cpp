// The Guide menu on the interface toolkit, driven as the shell drives it: its places follow where
// the shell is, each reaches its hook, a page staying over the menu and the rest closing it, it
// holds places and actions only, and every step that throws something away asks first.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/screen.hpp"

#include "guide_menu_controller.hpp"
#include "host_fakes.hpp"
#include "support/fake_interface_text.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"
#include "ui/screen_images.hpp"

namespace {

using namespace opensu;
using gpu2d::ui::Action;
using test::expect;

struct Rig {
    explicit Rig(const app::GuideContext& context = {}, bool machine = true)
        : scratch{OPENSU_TEST_SCRATCH, "guide-menu"}, retro{scratch.path() / "retro"},
          controller{ui.navigator,
                     {machine ? &power : nullptr, machine ? &session : nullptr, retro, images},
                     sounds,
                     app::GuideMenuController::Hooks{
                         .context =
                             [this] {
                                 return current;
                             },
                         .goTo =
                             [this](const ui::HomeStyle::Press& to) {
                                 calls.push_back("go to " + (to.folder ? library::key(*to.folder)
                                                                       : library::key(to.tab)));
                             },
                         .resume =
                             [this] {
                                 calls.emplace_back("resume");
                             },
                         .nowPlaying = page("nowPlaying"),
                         .downloads = page("downloads"),
                         .settings = page("settings"),
                         .online = page("online"),
                         .mods = page("mods"),
                         .takesMods =
                             [] {
                                 return false;
                             },
                         .conversation = page("conversation"),
                         .markRead =
                             [this](const std::string& friendId) {
                                 calls.push_back("read " + friendId);
                             },
                         .openSearch =
                             [this] {
                                 calls.emplace_back("search");
                             },
                         .closeGame =
                             [this] {
                                 calls.emplace_back("closeGame");
                             },
                         .suspendGame =
                             [this] {
                                 calls.emplace_back("suspendGame");
                             },
                         .openGameSettings =
                             [this] {
                                 calls.emplace_back("gameSettings");
                             },
                         .openKeyboard =
                             [this] {
                                 calls.emplace_back("keyboard");
                             },
                         .keepScreenTurn =
                             [] {
                             },
                         .screenOff =
                             [this] {
                                 calls.emplace_back("screenOff");
                             },
                         .installSession =
                             [this] {
                                 calls.emplace_back("install");
                             },
                         .minimise =
                             [this] {
                                 calls.emplace_back("minimise");
                             },
                         .quit =
                             [this] {
                                 calls.emplace_back("quit");
                             },
                         .say =
                             [this](const std::string& text, bool error) {
                                 said.push_back((error ? "error: " : "") + text);
                             },
                         .invite =
                             [this](const lan::Peer& peer) {
                                 calls.push_back("invite " + peer.name);
                             },
                         .kick =
                             [this](const std::string& peerId) {
                                 calls.push_back("kick " + peerId);
                             },
                         .continueHere =
                             [this] {
                                 calls.emplace_back("continue here");
                             },
                         .pickWindow =
                             [this](std::uint64_t window) {
                                 calls.push_back("window " + std::to_string(window));
                                 return !windowClosed;
                             },
                         .portSaves =
                             [this] {
                                 return portSaves;
                             },
                         .portAct =
                             [this](port::PortLink::Act act) {
                                 calls.push_back("port " + std::to_string(static_cast<int>(act)));
                             },
                         .portOnline =
                             [this] {
                                 return portOnline;
                             },
                         .showOn =
                             [this](const std::string& id) {
                                 calls.push_back("show on " + id);
                             }}},
          current{context} {
        current.places = ui::homePlaces(
            {{.tab = {library::Section::Home}, .label = "Home"},
             {.tab = {library::Section::Library}, .label = "Library"}},
            {.folders = {library::FolderTile{.id = "f1", .name = "Local Co-Op", .games = 59},
                         library::Launcher{.source = library::Source::Steam, .games = 1062},
                         library::Launcher{.source = library::Source::Gog, .games = 9},
                         library::Console{.system = "gb", .label = "Game Boy", .games = 3}}},
            true);
        current.place = "home";
    }

    /// `name` is a literal: a closure copied from it cannot throw.
    app::GuideMenuController::Page page(std::string_view name) {
        return {.isOpen =
                    [this, name] {
                        return shown == name;
                    },
                .open =
                    [this, name] {
                        calls.emplace_back(name);
                        shown = name;
                    },
                .close =
                    [this, name] {
                        calls.push_back("close " + std::string{name});
                        shown.clear();
                    }};
    }
    void open() {
        controller.toggle();
        ui.frame(1.0);
    }
    void press(Action action) {
        ui.navigator.act(action);
        ui.frame(1.0);
    }
    /// Moves the focus down to `id` and presses A.
    void choose(const std::string& id) {
        for (int i = 0; i < 20 && ui.navigator.focused() != id; ++i) {
            press(Action::Down);
        }
        expect(ui.navigator.focused() == id, ("the menu has " + id).c_str());
        press(Action::Accept);
    }
    /// Focuses row `id` of the card.
    void at(std::string_view id) {
        ui.navigator.focus(id);
        ui.frame(1.0);
    }
    /// Confirms the question on top with A: its action is focused.
    void confirm() {
        expect(ui.navigator.top() != nullptr && ui.navigator.top()->id() == "dialog",
               "the step asks first");
        expect(ui.navigator.focused() == "dialog/1", "with its action focused");
        press(Action::Accept);
    }
    [[nodiscard]] std::vector<std::string> places() const {
        std::vector<std::string> ids;
        for (const ui::SettingsRow& row : controller.places()) {
            if (row.kind != ui::RowKind::Heading) {
                ids.push_back(row.id);
            }
        }
        return ids;
    }

    test::ScratchDir scratch;
    test::InterfaceRig ui;
    gpu2d::ImageLoader loader;
    ui::IconAtlas icons{{}, loader};
    ui::ScreenImages images{loader, icons};
    test::FakePower power;
    test::FakeSessionMode session;
    app::RetroSession retro;
    audio::SdlSoundPlayer sounds;
    app::GuideMenuController controller;
    std::vector<std::string> calls;
    std::vector<std::string> said;
    /// What the hooks say the menu is over now.
    app::GuideContext current;
    /// The page open, over or under the menu.
    std::string shown;
    /// The running game is a fan port with the SDK.
    std::optional<port::Saves> portSaves;
    /// And has an online game, standing so.
    std::optional<std::string> portOnline;
    /// A window picked closed before the pick reached it.
    bool windowClosed{false};
};

/// A page covering the menu.
class CoverPage final : public gpu2d::ui::Screen {
  public:
    CoverPage() : Screen{"cover", "Cover"} {
    }
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget>
    build(const gpu2d::ui::Theme& /*theme*/) override {
        return std::make_unique<gpu2d::ui::Column>();
    }
};

void rowsAreReadAgainWhenAPageLeaves() {
    Rig rig{app::GuideContext{.inGame = true, .title = "Roboquest"}};
    const auto hasPlayers = [&rig] {
        const std::vector<std::string> ids = rig.places();
        return std::ranges::find(ids, "guide.players") != ids.end();
    };
    rig.open();
    rig.ui.navigator.push(std::make_unique<CoverPage>());
    rig.ui.frame(1.0);
    rig.controller.service();
    expect(!rig.controller.inFront(), "a page covers the menu");
    rig.current.guests.push_back(lan::Peer{.id = "ada", .name = "Ada"});
    rig.controller.service();
    expect(!hasPlayers(), "under a page the rows are not read");
    rig.ui.navigator.pop();
    rig.ui.frame(1.0);
    rig.controller.service();
    expect(hasPlayers(), "the page gone, they show the guest who joined");
}

void aPortSavesItself() {
    Rig rig{app::GuideContext{.inGame = true, .title = "Crossing"}};
    rig.portSaves = port::Saves{.save = true};
    rig.open();
    rig.choose("guide.saveState");
    expect(rig.calls == std::vector<std::string>{"port 0"}, "Save state makes the port's save");
    rig.calls.clear();
    rig.portSaves = port::Saves{.load = true, .undoLoad = true, .reason = "Not in a menu."};
    rig.ui.frame(1.0);
    rig.choose("guide.undoLoad");
    expect(rig.calls == std::vector<std::string>{"port 2"}, "a load can be undone");
    const std::vector<ui::SettingsRow> rows = rig.controller.places();
    const auto save = std::ranges::find(rows, "guide.saveState", &ui::SettingsRow::id);
    expect(save != rows.end() && save->kind == ui::RowKind::Info && save->note == "Not in a menu.",
           "while the port cannot save, the row says why");
}

void aPortsOnlineGameOpensItsCard() {
    Rig rig{app::GuideContext{.inGame = true, .title = "Crossing"}};
    rig.portOnline = "Waiting for a friend";
    rig.open();
    rig.choose("guide.online");
    expect(rig.calls == std::vector<std::string>{"online"} && rig.controller.isOpen(),
           "the card with the code opens over the menu");
}

void homePlacesReachTheirHooks() {
    Rig rig;
    rig.open();
    expect(rig.controller.isOpen() && rig.ui.navigator.focused() == "guide.place/home",
           "the menu opens on its first place");
    expect(rig.places() == std::vector<std::string>{"guide.place/home", "guide.place/library",
                                                    "guide.place/folders", "guide.place/consoles",
                                                    "guide.place/stores", "guide.search",
                                                    "guide.nowPlaying", "guide.downloads",
                                                    "guide.settings", "guide.power"},
           "over the home screen: the sections, the pages, then Power");
    rig.choose("guide.downloads");
    expect(rig.calls == std::vector<std::string>{"downloads"} && rig.controller.isOpen(),
           "a page opens over the menu");
    rig.controller.close();
    rig.ui.frame(1.0);
    expect(rig.calls.back() == "close downloads" && !rig.controller.isOpen(),
           "closing the menu takes the page it opened with it");
    rig.shown = "settings";
    rig.calls.clear();
    rig.open();
    rig.choose("guide.settings");
    expect(rig.calls.empty() && !rig.controller.isOpen() && rig.shown == "settings",
           "a page open under the menu shows when the menu closes");
    rig.shown.clear();
    rig.open();
    rig.press(Action::Back);
    expect(!rig.controller.isOpen(), "Back closes the menu");
    rig.open();
    rig.controller.toggle();
    rig.ui.frame(1.0);
    expect(!rig.controller.isOpen(), "Guide again closes it");
}

void thePlacesAreInTheMenu() {
    Rig rig;
    rig.current.place = library::key(
        library::Folder{library::Launcher{.source = library::Source::Steam, .games = 1062}});
    rig.open();
    expect(rig.ui.navigator.focused() == "guide.place/stores",
           "it opens on the stores when one is shown");
    const std::vector<ui::SettingsRow> rows = rig.controller.places();
    const auto named = [&rows](std::string_view label) {
        return std::ranges::find(rows, label, &ui::SettingsRow::label);
    };
    expect(named("All games") != rows.end() && named("Library") == rows.end(),
           "Library is All games where its folders are not in it");
    expect(named("Stores")->value == "Steam" && named("Consoles")->value.empty(),
           "the stores say which");
    rig.press(Action::Accept);
    expect(rig.ui.navigator.focused() == "guide.place/" + rig.current.place,
           "their page opens on it");
    rig.press(Action::Down);
    rig.press(Action::Accept);
    expect(rig.calls == std::vector<std::string>{"go to launcher:gog"} && !rig.controller.isOpen(),
           "a store chosen closes the menu and goes there");
    rig.open();
    rig.controller.openGroup("consoles");
    rig.ui.frame(1.0);
    expect(rig.ui.navigator.focused() == "guide.place/gb", "the consoles open by name");
    rig.press(Action::Back);
    expect(rig.controller.inFront(), "Back is the menu again");
    rig.press(Action::Right);
    expect(!rig.controller.isOpen(), "Right goes back to Home beside it");
}

void aGroupOpensByItself() {
    Rig rig;
    rig.controller.openGroup("stores");
    rig.ui.frame(1.0);
    expect(rig.controller.isOpen() && !rig.controller.atMenu() &&
               rig.ui.navigator.screens().size() == 1,
           "the stores' page without the menu under it");
    rig.press(Action::Back);
    expect(!rig.controller.isOpen(), "Back leads to where it was opened from");
    rig.controller.openGroup("stores");
    rig.ui.frame(1.0);
    rig.choose("guide.place/launcher:gog");
    expect(rig.calls == std::vector<std::string>{"go to launcher:gog"} && !rig.controller.isOpen(),
           "a store chosen closes it and goes there");
    rig.controller.openGroup("none");
    expect(!rig.controller.isOpen(), "a group that is gone opens nothing");
}

void aPressBesideItClosesIt() {
    Rig rig;
    rig.open();
    const gpu2d::Point beside{rig.ui.viewport.right() - 10.0f, rig.ui.viewport.bottom() - 10.0f};
    rig.ui.navigator.pointer({gpu2d::ui::PointerKind::Press, beside, 0.0f});
    rig.ui.frame(1.0);
    expect(!rig.controller.isOpen() && rig.calls.empty(), "a press beside the menu only closes it");
}

void onlyAGameThatSuspendsItselfIsOfferedIt() {
    Rig other{app::GuideContext{.inGame = true, .title = "Roboquest"}};
    other.open();
    expect(std::ranges::count(other.places(), "guide.suspendGame") == 0,
           "a game that cannot suspend itself has no Suspend game");
    Rig rig{app::GuideContext{.inGame = true, .title = "Example", .suspends = true}};
    rig.open();
    rig.choose("guide.suspendGame");
    expect(rig.calls == std::vector<std::string>{"suspendGame"} && !rig.controller.isOpen(),
           "one that can is asked at one press, and the menu goes");
}

void aStreamedGameHasTheSameTwoButtons() {
    Rig rig{
        app::GuideContext{.inGame = true, .remote = true, .title = "Example", .suspends = true}};
    rig.open();
    expect(std::ranges::count(rig.places(), "guide.closeGame") == 1,
           "a streamed game closes with Close game");
    rig.choose("guide.suspendGame");
    expect(rig.calls == std::vector<std::string>{"suspendGame"} && !rig.controller.isOpen(),
           "and is suspended with a button of its own");
}

void gameStepsAskFirst() {
    Rig rig{app::GuideContext{.inGame = true, .title = "Roboquest", .gameSettings = true}};
    rig.open();
    expect(rig.controller.title() == "Roboquest", "the game's title heads the menu");
    expect(rig.places() ==
               std::vector<std::string>{"guide.resume", "guide.closeGame", "guide.gameSettings",
                                        "guide.place/home", "guide.place/library",
                                        "guide.place/folders", "guide.place/consoles",
                                        "guide.place/stores", "guide.search", "guide.nowPlaying",
                                        "guide.downloads", "guide.settings", "guide.power"},
           "over a game: Resume, Close game, its settings, then the places and pages");
    rig.choose("guide.closeGame");
    rig.press(Action::Back);
    expect(rig.calls.empty() && rig.controller.isOpen(), "Back keeps the game");
    rig.press(Action::Accept);
    rig.confirm();
    expect(rig.calls == std::vector<std::string>{"closeGame"} && !rig.controller.isOpen(),
           "confirmed, the game closes with the menu");
    rig.open();
    rig.choose("guide.gameSettings");
    expect(rig.calls.back() == "gameSettings" && !rig.controller.isOpen(),
           "Game settings closes the menu and opens the game's Game settings");
}

void theLibraryOpensOverAGameAndResumeLeavesIt() {
    Rig rig{app::GuideContext{.inGame = true, .title = "Roboquest"}};
    rig.open();
    rig.choose("guide.place/library");
    expect(rig.calls == std::vector<std::string>{"go to library"} && !rig.controller.isOpen(),
           "in a game, Library closes the menu and shows the library");
    rig.open();
    expect(rig.ui.navigator.focused() == "guide.resume", "Resume is the menu's first row");
    rig.choose("guide.resume");
    expect(rig.calls.back() == "resume" && !rig.controller.isOpen(),
           "Resume closes the menu and brings the game back");
}

void keyboardTypesIntoTheGame() {
    Rig rig{app::GuideContext{.inGame = true, .title = "Roboquest", .typesIntoGame = true}};
    rig.open();
    expect(rig.places().size() > 1 && rig.places()[1] == "guide.keyboard",
           "where it can type into the game, Keyboard follows Resume");
    rig.choose("guide.keyboard");
    expect(rig.calls == std::vector<std::string>{"keyboard"} && !rig.controller.isOpen(),
           "Keyboard closes the menu and opens the keyboard over the game");
}

void togetherPagesInviteAndKick() {
    Rig rig{app::GuideContext{.inGame = true,
                              .title = "Roboquest",
                              .takesGuests = true,
                              .invitable = {lan::Peer{"attic", "Attic"}},
                              .guests = {lan::Peer{"loft", "Loft"}}}};
    rig.open();
    expect(rig.places() ==
               std::vector<std::string>{"guide.resume", "guide.closeGame", "guide.invite",
                                        "guide.players", "guide.place/home", "guide.place/library",
                                        "guide.place/folders", "guide.place/consoles",
                                        "guide.place/stores", "guide.search", "guide.nowPlaying",
                                        "guide.downloads", "guide.settings", "guide.power"},
           "over a game that takes guests: Invite to play, and Players with guests in it");
    rig.choose("guide.invite");
    rig.choose("guide.invite/attic");
    expect(rig.calls == std::vector<std::string>{"invite Attic"} && rig.controller.isOpen(),
           "picking a peer invites it and goes back to the menu");
    rig.choose("guide.players");
    rig.choose("guide.kick/loft");
    expect(rig.calls.size() == 1, "Kick asks first");
    rig.confirm();
    expect(rig.calls.back() == "kick loft" && !rig.controller.isOpen(),
           "confirmed, the guest goes and the menu closes");
}

void playersContinueHereTakesTheSeatBack() {
    Rig rig{app::GuideContext{.inGame = true,
                              .title = "Tetris",
                              .guests = {lan::Peer{"ally", "Ally"}},
                              .seatThere = lan::Peer{"ally", "Ally"}}};
    rig.open();
    rig.choose("guide.players");
    expect(rig.ui.navigator.focused() == "guide.continueHere",
           "with a guest in the player's seat, Players leads with Continue here");
    rig.choose("guide.continueHere");
    expect(rig.calls.empty(), "Continue here asks first");
    rig.confirm();
    expect(rig.calls == std::vector<std::string>{"continue here"} && !rig.controller.isOpen(),
           "confirmed, the seat comes back here and the menu closes");
}

void windowsPutOneInFront() {
    Rig rig{app::GuideContext{
        .inGame = true,
        .title = "Editor",
        .windows = {app::StageWindow{.id = 7, .title = "Level", .inFront = true},
                    app::StageWindow{.id = 9, .title = "Tools"}, app::StageWindow{.id = 11}}}};
    rig.open();
    expect(rig.places().size() > 1 && rig.places()[1] == "guide.windows",
           "a game with more than one window has Windows");
    const std::vector<ui::SettingsRow> rows = rig.controller.windows();
    expect(rows.size() == 3 && rows[0].label == "Level" && rows[1].label == "Tools",
           "its windows by title");
    expect(rows[0].note == "In front" && rows[1].note.empty(), "the one in front marked");
    expect(rows[2].label == "Window 3", "one whose title cannot be read by its place");
    rig.choose("guide.windows");
    rig.choose("guide.window/9");
    expect(rig.calls == std::vector<std::string>{"window 9", "resume"} && !rig.controller.isOpen(),
           "picking one puts it in front and goes back to the game");
}

void aClosedWindowIsSaid() {
    Rig rig{app::GuideContext{.inGame = true,
                              .title = "Editor",
                              .windows = {app::StageWindow{.id = 7, .title = "Level"},
                                          app::StageWindow{.id = 9, .title = "Tools"}}}};
    rig.open();
    rig.choose("guide.windows");
    rig.current.windows.clear();
    rig.windowClosed = true;
    rig.choose("guide.window/9");
    expect(rig.said == std::vector<std::string>{"error: That window has closed."} &&
               rig.controller.isOpen(),
           "a window that closed meanwhile is said, and the menu stays");
    const std::vector<std::string> ids = rig.places();
    expect(std::ranges::find(ids, "guide.windows") == ids.end(),
           "with one window left there is nothing to switch to");
}

void theGuideHoldsPlacesAndActionsOnly() {
    Rig rig;
    rig.open();
    rig.press(Action::Left);
    expect(rig.ui.navigator.focused() == "guide.place/home",
           "beside the places there is nothing to move to: changes live in Quick settings");
    expect(std::ranges::all_of(rig.places(),
                               [](const std::string& id) {
                                   return id.starts_with("guide.");
                               }),
           "every row is a place or an action");
}

void powerAsksAndSaysRefusals() {
    Rig rig;
    rig.open();
    rig.choose("guide.power");
    expect(rig.ui.navigator.top() != nullptr && rig.ui.navigator.top()->id() == "guide.power",
           "Power opens its list over the menu");
    rig.choose("power.restart");
    rig.power.refusal = "not allowed";
    rig.confirm();
    expect(rig.power.performed == std::vector<host::PowerAction>{host::PowerAction::Restart},
           "confirmed, Restart goes to power");
    expect(!rig.controller.isOpen() && rig.said == std::vector<std::string>{"error: Restart: "
                                                                            "not allowed"},
           "the menu closes and a refusal is said with what was refused");
    rig.open();
    rig.choose("guide.power");
    rig.choose("power.installSession");
    expect(rig.calls == std::vector<std::string>{"install"},
           "Install session mode opens its dialog");
}

void screenOffLeavesTheMenuOpen() {
    Rig rig{app::GuideContext{.turnsScreenOff = true, .loginSession = true}};
    rig.open();
    rig.choose("guide.power");
    rig.choose("power.screenOff");
    expect(rig.calls == std::vector<std::string>{"screenOff"} && rig.controller.isOpen(),
           "Screen off turns it off and keeps the menu, which holds the controls");
}

void otherScreenMovesThere() {
    Rig rig{app::GuideContext{
        .inGame = true,
        .otherScreen =
            host::Screen{.id = "eDP-1", .name = "Built-in screen", .mode = {}, .builtIn = true}}};
    rig.open();
    rig.choose("guide.otherScreen");
    expect(rig.calls == std::vector<std::string>{"show on eDP-1"} && !rig.controller.isOpen(),
           "the picture moves to the other screen and the game is played on");
}

void sessionInstalledOffersTheSwitch() {
    Rig rig{app::GuideContext{.inGame = false,
                              .title = {},
                              .gameSettings = false,
                              .loginSession = false,
                              .sessionInstalled = true}};
    rig.open();
    rig.choose("guide.power");
    rig.choose("power.toSession");
    rig.confirm();
    expect(rig.session.calls == std::vector<std::string>{"session"},
           "the switch to session mode asks first, then switches");
    Rig login{app::GuideContext{
        .inGame = false, .title = {}, .gameSettings = false, .loginSession = true}};
    login.open();
    login.choose("guide.power");
    login.choose("power.toDesktop");
    expect(login.session.calls == std::vector<std::string>{"desktop"},
           "as the login session, Switch to desktop ends it");
    const std::vector<ui::SettingsRow> loginPower = login.controller.power();
    expect(std::ranges::none_of(loginPower,
                                [](const ui::SettingsRow& row) {
                                    return row.id == "power.quit";
                                }),
           "as the login session there is no Quit " OPENSU_DISPLAY_NAME
           ": the display manager would start it "
           "again");
}

void quitAsksFirst() {
    Rig rig;
    rig.open();
    rig.choose("guide.power");
    rig.choose("power.quit");
    expect(rig.calls.empty(), "Quit " OPENSU_DISPLAY_NAME " asks before it closes anything");
    rig.confirm();
    expect(rig.calls == std::vector<std::string>{"quit"} && !rig.controller.isOpen(),
           "confirmed, Quit " OPENSU_DISPLAY_NAME " closes the menu and quits");
}

void minimiseLeavesAtOnce() {
    Rig rig;
    rig.open();
    rig.choose("guide.power");
    rig.choose("power.minimise");
    expect(rig.calls == std::vector<std::string>{"minimise"} && !rig.controller.isOpen(),
           "Minimise " OPENSU_DISPLAY_NAME " closes the menu and minimises without asking");
}

void withoutPowerOrSessionPowerOnlyLeaves() {
    Rig rig{{}, false};
    rig.open();
    const std::vector<ui::SettingsRow> power = rig.controller.power();
    expect(power.size() == 2 && power.front().id == "power.minimise" &&
               power.back().id == "power.quit" &&
               std::ranges::count(rig.places(), "guide.power") == 1,
           "without power or session mode, Power holds Minimise and Quit " OPENSU_DISPLAY_NAME);
}

} // namespace

int main() try {
    homePlacesReachTheirHooks();
    aPortSavesItself();
    aPortsOnlineGameOpensItsCard();
    thePlacesAreInTheMenu();
    aGroupOpensByItself();
    aPressBesideItClosesIt();
    rowsAreReadAgainWhenAPageLeaves();
    gameStepsAskFirst();
    onlyAGameThatSuspendsItselfIsOfferedIt();
    aStreamedGameHasTheSameTwoButtons();
    theLibraryOpensOverAGameAndResumeLeavesIt();
    keyboardTypesIntoTheGame();
    togetherPagesInviteAndKick();
    playersContinueHereTakesTheSeatBack();
    windowsPutOneInFront();
    aClosedWindowIsSaid();
    theGuideHoldsPlacesAndActionsOnly();
    powerAsksAndSaysRefusals();
    screenOffLeavesTheMenuOpen();
    otherScreenMovesThere();
    sessionInstalledOffersTheSwitch();
    withoutPowerOrSessionPowerOnlyLeaves();
    minimiseLeavesAtOnce();
    quitAsksFirst();
    std::printf("guide menu controller: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
