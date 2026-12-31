// The Now playing page through its controller: the game here and the paired openSUs' running games
// with where, how long and who; Resume, Play here, and Close asking first and reaching the game's
// owner, offered on a paired game only to its player or where that openSU gives control.
#include "now_playing_controller.hpp"

#include <chrono>
#include <cstdio>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "now_playing_screen.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"
#include "ui/screen_images.hpp"

namespace {

using namespace opensu;
using app::NowPlayingAction;
using gpu2d::ui::Action;
using test::expect;
using Clock = std::chrono::system_clock;

library::Game paired(std::string id, std::string title, std::vector<std::string> playing) {
    library::Game game;
    game.id = std::move(id);
    game.title = std::move(title);
    game.source = library::Source::Remote;
    game.hostId = "desk";
    game.hostName = "Desk";
    game.playingAs = std::move(playing);
    return game;
}

std::string nameOf(const std::string& id) {
    return id == "ana" ? "Ana" : id == "ben" ? "Ben" : std::string{};
}

void entriesSayWhereHowLongAndWho() {
    const Clock::time_point now = Clock::now();
    library::Game local;
    local.id = "rom:kirby";
    local.title = "Kirby";
    local.artwork = "kirby.png";
    const app::NowPlayingHere here{
        .game = local, .started = now - std::chrono::minutes{65}, .scope = {}, .players = {}};
    library::Game theirs = paired("lan:desk:1", "Celeste", {"ben", "cy"});
    theirs.runningSince = now - std::chrono::seconds{20};
    library::Game unknownStart = paired("lan:desk:2", "Hades", {"cy"});
    const library::Game idle = paired("lan:desk:3", "Idle", {});
    library::Game mine = paired("lan:desk:4", "Tunic", {"ana"});
    const std::vector<library::Game> games{theirs, idle, unknownStart, mine};
    const std::vector<app::NowPlayingEntry> entries = app::nowPlayingEntries(app::NowPlayingLook{
        .here = {&here, 1}, .games = games, .profile = "ana", .nameOf = nameOf, .now = now});
    expect(entries.size() == 4, "the game here and the three running there; an idle one is not");
    expect(entries[0].key == "rom:kirby" && entries[0].where == "Here" &&
               entries[0].running == "Running 1 h 5 min" && entries[0].players == "Played by Ana" &&
               entries[0].cover == "kirby.png",
           "the game here first, played by the profile here");
    expect(entries[0].actions ==
               std::vector<NowPlayingAction>{NowPlayingAction::Resume, NowPlayingAction::Close},
           "it can be resumed or closed");
    expect(entries[1].where == "On Desk" && entries[1].running == "Just started" &&
               entries[1].players == "Played by Ben and a profile not here",
           "a paired game says where, since when and who");
    expect(entries[1].actions ==
               std::vector<NowPlayingAction>{NowPlayingAction::PlayHere, NowPlayingAction::Close},
           "another profile's game there is played here or closed");
    expect(entries[2].running == "Running" &&
               entries[2].actions == std::vector<NowPlayingAction>{NowPlayingAction::PlayHere,
                                                                   NowPlayingAction::Close},
           "with no start told, it just runs");
    expect(entries[3].actions ==
               std::vector<NowPlayingAction>{NowPlayingAction::PlayHere, NowPlayingAction::Close},
           "the profile's own game there can be closed");
    library::Game unlinked = paired("lan:desk:5", "Kirby", {});
    unlinked.runningSince = now;
    const std::vector<library::Game> streamed{unlinked};
    const std::vector<app::NowPlayingEntry> unnamed = app::nowPlayingEntries(app::NowPlayingLook{
        .here = {}, .games = streamed, .profile = "ana", .nameOf = nameOf, .now = now});
    expect(unnamed.size() == 1 && unnamed[0].running == "Just started" &&
               unnamed[0].players.empty(),
           "one whose player the host cannot name still runs, with nobody claimed");
    const std::vector<app::NowPlayingEntry> none = app::nowPlayingEntries(app::NowPlayingLook{
        .here = {}, .games = {}, .profile = "ana", .nameOf = nameOf, .now = now});
    expect(none.empty(), "nothing running, no entries");
}

void aSuspendedGameWaitsThereToBeResumed() {
    const Clock::time_point now = Clock::now();
    library::Game waits;
    waits.id = "own:crossing";
    waits.title = "Crossing";
    library::Game other;
    other.id = "own:other";
    const std::vector<library::Game> games{other, waits};
    const std::vector<app::NowPlayingEntry> entries = app::nowPlayingEntries(app::NowPlayingLook{
        .here = {}, .suspended = {{waits.id, now}}, .games = games, .now = now});
    expect(entries.size() == 1 && entries[0].key == waits.id &&
               entries[0].running.starts_with("Suspended") &&
               entries[0].actions == std::vector<NowPlayingAction>{NowPlayingAction::Resume},
           "a suspended game is listed and can only be resumed, since it is closed");
}

void tasksFollowTheGames() {
    const Clock::time_point now = Clock::now();
    library::Game local;
    local.id = "rom:kirby";
    local.title = "Kirby";
    const app::NowPlayingHere here{
        .game = local, .started = now, .scope = "opensu-7-game-1.scope", .players = {}};
    std::vector<app::ScopeTask> scopes{
        app::scopeKindOf("opensu-7-stage.scope", "opensu-7"),
        app::scopeKindOf("opensu-7-game-1.scope", "opensu-7"),
        app::scopeKindOf("opensu-7-browser.scope", "opensu-7"),
        app::scopeKindOf("opensu-7-helper.scope", "opensu-7"),
    };
    scopes[1].cpuPercent = 40.0;
    scopes[2].since = now - std::chrono::minutes{3};
    const std::vector<app::ProcessTask> processes{
        app::ProcessTask{.pid = 42, .name = "game", .user = "ana", .own = true},
        app::ProcessTask{.pid = 1, .name = "init", .user = "root", .own = false}};
    const std::vector<app::NowPlayingEntry> entries =
        app::nowPlayingEntries(app::NowPlayingLook{.here = {&here, 1},
                                                   .games = {},
                                                   .profile = "ana",
                                                   .nameOf = nameOf,
                                                   .now = now,
                                                   .scopes = scopes,
                                                   .processes = processes});
    expect(entries.size() == 6, "the game, an app, two services and two processes");
    expect(entries[0].key == "rom:kirby" && entries[0].cost.starts_with("CPU 40% "),
           "the game here carries its scope's cost");
    expect(entries[1].section == app::TaskSection::Apps && entries[1].title == "Web browser" &&
               entries[1].running == "Running 3 min" &&
               entries[1].actions == std::vector<NowPlayingAction>{NowPlayingAction::Stop},
           "the browser is an app that can be stopped");
    expect(entries[2].section == app::TaskSection::Services && entries[2].title == "Game stage" &&
               entries[2].actions.empty(),
           "openSU's own stage is shown, never stopped from here");
    expect(entries[3].title == "helper" &&
               entries[3].actions == std::vector<NowPlayingAction>{NowPlayingAction::Stop},
           "another scope can be stopped");
    expect(entries[4].key == "pid:42" && entries[4].where == "ana" &&
               entries[4].actions == std::vector<NowPlayingAction>{NowPlayingAction::Stop},
           "the player's own process can be stopped");
    expect(entries[5].key == "pid:1" && entries[5].actions.empty(),
           "another user's process cannot");
}

/// Several games here are each listed with their own scope's cost.
void everyGameHereIsListed() {
    const Clock::time_point now = Clock::now();
    library::Game first;
    first.id = "steam:1";
    first.title = "Snakebird";
    library::Game second;
    second.id = "steam:2";
    second.title = "Celeste";
    const std::vector<app::NowPlayingHere> here{
        app::NowPlayingHere{
            .game = second, .started = now, .scope = "opensu-7-game-2.scope", .players = {}},
        app::NowPlayingHere{
            .game = first, .started = now, .scope = "opensu-7-game-1.scope", .players = {}}};
    std::vector<app::ScopeTask> scopes{app::scopeKindOf("opensu-7-game-1.scope", "opensu-7"),
                                       app::scopeKindOf("opensu-7-game-2.scope", "opensu-7")};
    scopes[0].cpuPercent = 10.0;
    scopes[1].cpuPercent = 30.0;
    const std::vector<app::NowPlayingEntry> entries =
        app::nowPlayingEntries(app::NowPlayingLook{.here = here,
                                                   .games = {},
                                                   .profile = "ana",
                                                   .nameOf = nameOf,
                                                   .now = now,
                                                   .scopes = scopes});
    expect(entries.size() == 2 && entries[0].key == "steam:2" && entries[1].key == "steam:1",
           "both games here, the one in front first, and their scopes are not listed again");
    expect(entries[0].where == "Here" && entries[1].where == "Here", "each is here");
    expect(entries[0].cost.starts_with("CPU 30% ") && entries[1].cost.starts_with("CPU 10% "),
           "each carries its own scope's cost");
}

struct Rig {
    Rig()
        : controller{ui.navigator,
                     chrome,
                     images,
                     sounds,
                     tasks,
                     app::NowPlayingController::Sources{
                         .here =
                             [this] {
                                 return here;
                             },
                         .suspended =
                             [] {
                                 return std::map<std::string, Clock::time_point>{};
                             },
                         .games = [this]() -> const std::vector<library::Game>& {
                             return games;
                         },
                         .profile =
                             [] {
                                 return std::string{"ana"};
                             },
                         .nameOf = nameOf},
                     app::NowPlayingController::Hooks{
                         .resume =
                             [this](const std::string& id) {
                                 calls.push_back("resume " + id);
                             },
                         .closeHere =
                             [this](const std::string& id) {
                                 calls.push_back("close here " + id);
                             },
                         .playHere =
                             [this](const library::Game& game) {
                                 calls.push_back("play " + game.title);
                             },
                         .closeThere =
                             [this](const library::Game& game, const std::string& profile) {
                                 calls.push_back("close " + game.title + " as " + profile);
                             },
                         .stopBrowser =
                             [this] {
                                 calls.emplace_back("stop browser");
                             }}} {
    }

    void press(Action action) {
        ui.navigator.act(action);
        ui.frame(1.0);
    }
    [[nodiscard]] std::string top() const {
        const gpu2d::ui::Screen* screen = ui.navigator.top();
        return screen == nullptr ? std::string{} : screen->id();
    }

    test::InterfaceRig ui;
    gpu2d::ImageLoader loader;
    ui::IconAtlas icons{{}, loader};
    ui::ScreenImages images{loader, icons};
    const ui::Chrome chrome{.width = 1280.0f};
    audio::SdlSoundPlayer sounds;
    app::TaskSampler tasks{"opensu-test-none"};
    std::vector<app::NowPlayingHere> here;
    std::vector<library::Game> games;
    std::vector<std::string> calls;
    app::NowPlayingController controller;
};

void buttonsReachTheirOwners() {
    Rig rig;
    library::Game local;
    local.id = "rom:kirby";
    local.title = "Kirby";
    rig.here = {app::NowPlayingHere{
        .game = local, .started = Clock::now(), .scope = {}, .players = {"ana"}}};
    library::Game hades = paired("lan:desk:2", "Hades", {"cy"});
    rig.games = {hades};
    rig.controller.open();
    rig.ui.frame(1.0);
    expect(rig.controller.isOpen() && rig.top() == "nowPlaying", "the page opens");
    expect(rig.ui.navigator.focused() == app::nowPlayingButtonId("rom:kirby", 0),
           "on the game here's Resume");
    rig.press(Action::Accept);
    expect(rig.calls == std::vector<std::string>{"resume rom:kirby"},
           "Resume brings the game back");
    rig.ui.navigator.focus(app::nowPlayingButtonId("lan:desk:2", 0));
    rig.press(Action::Accept);
    expect(rig.calls.back() == "play Hades", "Play here starts the paired game here");
    rig.ui.navigator.focus(app::nowPlayingButtonId("lan:desk:2", 1));
    rig.press(Action::Accept);
    const auto* question = dynamic_cast<const gpu2d::ui::Dialog*>(rig.ui.navigator.top());
    expect(question != nullptr && question->title() == "Close Hades?" &&
               question->body().find("closes on Desk") != std::string::npos,
           "Close asks first, naming where it closes");
    expect(rig.calls.size() == 2, "nothing closes before the answer");
    rig.press(Action::Right);
    rig.press(Action::Accept);
    expect(rig.calls.back() == "close Hades as ana", "confirmed, its host is asked as the profile");
    expect(rig.top() == "nowPlaying", "and the page stays");
    rig.ui.navigator.focus(app::nowPlayingButtonId("rom:kirby", 1));
    rig.press(Action::Accept);
    rig.press(Action::Back);
    expect(rig.calls.size() == 3 && rig.top() == "nowPlaying", "Back keeps the game here");
    rig.ui.navigator.focus(app::nowPlayingButtonId("rom:kirby", 1));
    rig.press(Action::Accept);
    rig.press(Action::Right);
    rig.press(Action::Accept);
    expect(rig.calls.back() == "close here rom:kirby", "confirmed, the game here ends");
    rig.press(Action::Secondary);
    expect(rig.controller.everyProcess(), "X shows every process");
    rig.press(Action::Secondary);
    expect(!rig.controller.everyProcess(), "and back to openSU's tasks");
    rig.press(Action::Back);
    expect(!rig.controller.isOpen(), "Back closes the page");
}

} // namespace

int main() try {
    entriesSayWhereHowLongAndWho();
    aSuspendedGameWaitsThereToBeResumed();
    tasksFollowTheGames();
    everyGameHereIsListed();
    buttonsReachTheirOwners();
    std::printf("now playing controller: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
