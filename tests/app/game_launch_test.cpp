// Several games at once through GameLaunch and the real handoff, against throwaway processes: two
// games run side by side, the later one in front; closing the one behind ends only it; the one
// left stays in front; a running game and a second runner game are refused.

#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "embed_socket.hpp"
#include "game_launch.hpp"
#include "launch/containment.hpp"
#include "launch/handoff.hpp"
#include "launch/process_tree.hpp"
#include "launch_mailbox.hpp"
#include "retro_session.hpp"
#include "support/fake_steam_gate.hpp"

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using opensu::app::GameLaunch;
using opensu::library::Game;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

bool waitUntil(const std::function<bool()>& predicate, std::chrono::seconds timeout) {
    const Clock::time_point until = Clock::now() + timeout;
    while (Clock::now() < until) {
        if (predicate()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{50});
    }
    return predicate();
}

struct Fixture {
    fs::path base{fs::path{OPENSU_TEST_SCRATCH} /
                  ("opensu-game-launch-test-" + std::to_string(getpid()))};

    Fixture() {
        fs::remove_all(base);
        fs::create_directories(base);
    }
    ~Fixture() {
        fs::remove_all(base);
    }
    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    /// A game that sleeps, its script named after a marker its hint matches.
    [[nodiscard]] Game game(const std::string& id) const {
        const std::string marker = "opensu-game-launch-" + id + "-" + std::to_string(getpid());
        const fs::path script = base / (marker + ".sh");
        std::ofstream{script} << "#!/bin/sh\nsleep 60\n";
        Game game;
        game.id = id;
        game.title = id;
        game.source = opensu::library::Source::Epic;
        game.installed = true;
        game.processHint = marker;
        game.launch.program = "/bin/sh";
        game.launch.args = {script.string()};
        return game;
    }
};

void twoGamesRunAndCloseApart() {
    const Fixture fixture;
    opensu::test::FakeSteamGate steam;
    opensu::launch::Handoff handoff{{"/usr/bin", "/bin"},
                                    "opensu-game-launch-test-" + std::to_string(getpid()),
                                    steam,
                                    nullptr,
                                    fixture.base / "games",
                                    opensu::launch::chooseContainment(),
                                    {}};
    opensu::app::LaunchMailbox mailbox;
    opensu::app::RetroSession retro{fixture.base / "retro"};
    const opensu::app::EmbedSocket embed{fixture.base / "embed", [] {
                                             return std::string{};
                                         }};
    GameLaunch launches{handoff, mailbox, retro, embed};
    const Game first = fixture.game("first");
    const Game second = fixture.game("second");

    expect(launches.start(first, {}, false), "the first game starts");
    expect(waitUntil(
               [&] {
                   return opensu::launch::ProcessTree::anyMatches(first.processHint);
               },
               std::chrono::seconds{20}),
           "the first game runs");
    expect(!launches.admits(first, false, {}).empty(), "a running game is not started again");
    expect(!launches.admits(second, true, {}).empty(),
           "openSU's own runner does not play beside another game");
    expect(launches.start(second, {}, false), "a second game starts beside the first");
    expect(waitUntil(
               [&] {
                   return opensu::launch::ProcessTree::anyMatches(second.processHint);
               },
               std::chrono::seconds{20}),
           "the second game runs");
    expect(launches.count() == 2 && launches.front().id == "second",
           "both run, the one started last in front");
    expect(launches.games().size() == 2 && !launches.games()[0].group.empty() &&
               launches.games()[0].group != launches.games()[1].group,
           "each runs in a group of its own");
    expect(launches.playing().get() == std::vector<std::string>{"first", "second"},
           "both are told as playing, in the order started");

    expect(launches.close("first"), "the game behind is closed by its id");
    expect(waitUntil(
               [&] {
                   return !opensu::launch::ProcessTree::anyMatches(first.processHint);
               },
               std::chrono::seconds{20}),
           "the closed game's processes are gone");
    std::optional<Game> ended;
    expect(waitUntil(
               [&] {
                   ended = launches.takeEnded();
                   return ended.has_value();
               },
               std::chrono::seconds{20}),
           "its end is told");
    expect(ended.has_value() && ended->id == "first", "the end told is the closed game's");
    expect(opensu::launch::ProcessTree::anyMatches(second.processHint) && launches.count() == 1 &&
               launches.runs(second),
           "the other game goes on");
    expect(launches.front().id == "second", "and stays in front");
    expect(launches.playing().get() == std::vector<std::string>{"second"},
           "the ended game plays no more");

    expect(launches.start(first, {}, false), "the first game starts again");
    expect(launches.front().id == "first", "the game started last is in front");
    expect(launches.bringToFront("second") && launches.front().id == "second",
           "the player's choice puts the other in front");
    expect(!launches.bringToFront("none"), "a game that does not run cannot come to front");
}

/// A game with several ways to start asks for one, and starts so.
void thePlayerPicksHowAGameStarts() {
    const Fixture fixture;
    opensu::test::FakeSteamGate steam;
    opensu::launch::Handoff handoff{{"/usr/bin", "/bin"},
                                    "opensu-game-routes-test-" + std::to_string(getpid()),
                                    steam,
                                    nullptr,
                                    fixture.base / "games",
                                    opensu::launch::chooseContainment(),
                                    {}};
    opensu::app::LaunchMailbox mailbox;
    opensu::app::RetroSession retro{fixture.base / "retro"};
    const opensu::app::EmbedSocket embed{fixture.base / "embed", [] {
                                             return std::string{};
                                         }};
    GameLaunch launches{handoff, mailbox, retro, embed};
    Game game = fixture.game("routes");
    const fs::path said = fixture.base / "said";
    std::ofstream{game.launch.args.front()} << "#!/bin/sh\necho \"$@\" > " << said.string()
                                            << "\nsleep 60\n";
    game.routes = {{.label = "Play", .pick = {"--option", "0"}},
                   {.label = "Settings", .pick = {"--option", "1"}}};
    const auto asked = [&] {
        return mailbox.openQuestion().has_value();
    };

    expect(launches.start(game, {}, false), "the game's start is taken");
    expect(waitUntil(asked, std::chrono::seconds{20}) && !fs::exists(said),
           "the player is asked first");
    const std::optional<opensu::app::LaunchMailbox::Question> question = mailbox.openQuestion();
    expect(question && question->asked.answers.size() == 2, "with both ways to pick from");
    mailbox.answer("routes", {.value = "1"});
    expect(waitUntil(
               [&] {
                   std::ifstream in{said};
                   std::string line;
                   return std::getline(in, line) && line == "--option 1";
               },
               std::chrono::seconds{20}),
           "the game starts the way picked");
    launches.closeAll();
    expect(waitUntil(
               [&] {
                   return launches.takeEnded().has_value();
               },
               std::chrono::seconds{20}),
           "and ends");

    fs::remove(said);
    expect(launches.start(game, {}, false) && waitUntil(asked, std::chrono::seconds{20}),
           "it asks at every start");
    mailbox.answer("routes", {});
    expect(waitUntil(
               [&] {
                   return launches.takeEnded().has_value();
               },
               std::chrono::seconds{20}) &&
               !fs::exists(said),
           "cancelled, nothing starts");
}

/// A launcher that needs the player's agreement runs again with it, and its steps are told until
/// the game is there; without it the game does not start.
void aLauncherAsksThenTellsItsSteps() {
    const Fixture fixture;
    opensu::test::FakeSteamGate steam;
    opensu::launch::Handoff handoff{{"/usr/bin", "/bin"},
                                    "opensu-game-consent-test-" + std::to_string(getpid()),
                                    steam,
                                    nullptr,
                                    fixture.base / "games",
                                    opensu::launch::chooseContainment(),
                                    {}};
    opensu::app::LaunchMailbox mailbox;
    opensu::app::RetroSession retro{fixture.base / "retro"};
    const opensu::app::EmbedSocket embed{fixture.base / "embed", [] {
                                             return std::string{};
                                         }};
    GameLaunch launches{handoff, mailbox, retro, embed};
    Game game = fixture.game("consent");
    const fs::path go = fixture.base / "go";
    // Not named by the game's hint, as a launcher is not.
    const fs::path launcher = fixture.base / "launcher.sh";
    std::ofstream{launcher} << "#!/bin/sh\n[ \"$1\" = --agreed ] || exit 78\n"
                            << "echo working > \"$STEPS\"\nwhile [ ! -e " << go.string()
                            << " ]; do [ -d " << fixture.base.string()
                            << " ] || exit 1; sleep 0.1; done\n"
                            << "echo done >> \"$STEPS\"\nexec /bin/sh " << game.launch.args.front()
                            << "\n";
    game.launch.args = {launcher.string()};
    game.launch.consent = opensu::library::LaunchConsent{
        .status = 78, .text = "May it?", .agree = "Continue", .args = {"--agreed"}};
    game.launch.steps = opensu::library::LaunchSteps{
        .variable = "STEPS", .read = [](std::string_view line) -> std::optional<std::string> {
            return line == "working" ? "Working" : "";
        }};
    const auto asked = [&] {
        return mailbox.openQuestion().has_value();
    };
    std::optional<opensu::launch::LaunchProgress> progress;
    const auto told = [&](opensu::launch::LaunchProgress::Stage stage, const std::string& task) {
        return waitUntil(
            [&] {
                if (auto now = mailbox.takeProgress()) {
                    progress = std::move(now);
                }
                return progress && progress->stage == stage && progress->task == task;
            },
            std::chrono::seconds{20});
    };
    const auto over = [&] {
        return launches.takeEnded().has_value();
    };

    expect(launches.start(game, {}, false) && waitUntil(asked, std::chrono::seconds{20}),
           "the player is asked once the launcher says it needs it");
    const std::optional<opensu::app::LaunchMailbox::Question> question = mailbox.openQuestion();
    expect(question && question->asked.text == "May it?", "in the launch's words");
    mailbox.answer("consent", {});
    expect(waitUntil(over, std::chrono::seconds{20}), "cancelled, the launch is over");
    const auto toast = mailbox.takeToast();
    expect(toast && !toast->error, "which is no failure");

    expect(launches.start(game, {}, false) && waitUntil(asked, std::chrono::seconds{20}),
           "the next start asks again");
    mailbox.answer("consent", {.value = "yes"});
    expect(told(opensu::launch::LaunchProgress::Stage::Preparing, "Working"),
           "agreed, the launcher's work is told");
    expect(!mailbox.gameRunning(), "with no game shown yet");
    std::ofstream{go} << "go";
    expect(waitUntil(
               [&] {
                   return mailbox.gameRunning();
               },
               std::chrono::seconds{20}),
           "the game shows once that work is over");
    launches.closeAll();
    expect(waitUntil(over, std::chrono::seconds{20}), "and ends");
    expect(std::ranges::none_of(fs::directory_iterator{fixture.base / "games"},
                                [](const fs::directory_entry& entry) {
                                    return entry.path().extension() == ".steps";
                                }),
           "its steps' file goes with it");
}

/// What a launch asks stands until answered, one launch's at a time.
void questionsAreAskedOneAtATime() {
    using Question = opensu::app::LaunchMailbox::Question;
    using Reply = opensu::launch::SteamLaunchReply;
    opensu::app::LaunchMailbox mailbox;
    const Question fish{.gameId = "steam:1", .title = "Fish"};
    const Question bird{.gameId = "steam:2", .title = "Bird"};
    expect(!mailbox.openQuestion(), "no question at first");
    expect(!mailbox.ask(fish) && mailbox.openQuestion() == fish, "a launch asks");
    expect(!mailbox.ask(bird) && mailbox.openQuestion() == fish, "another waits its turn");
    mailbox.answer("steam:2", Reply{"1"});
    expect(!mailbox.ask(fish), "an answer to another question is none");
    mailbox.answer("steam:1", Reply{"1"});
    expect(!mailbox.openQuestion(), "an answered question comes down");
    expect(!mailbox.ask(bird), "the answer is not the other launch's");
    expect(mailbox.ask(fish) == Reply{"1"}, "the launch gets its answer");
    expect(!mailbox.ask(bird) && mailbox.openQuestion() == bird, "then the other asks");
    mailbox.withdrawQuestion("steam:1");
    expect(mailbox.openQuestion() == bird, "a launch over takes down only its own question");
    mailbox.withdrawQuestion("steam:2");
    expect(!mailbox.openQuestion(), "and the question goes with its launch");
}

} // namespace

int main() {
    questionsAreAskedOneAtATime();
    twoGamesRunAndCloseApart();
    thePlayerPicksHowAGameStarts();
    aLauncherAsksThenTellsItsSteps();
    std::printf("game launch: all checks passed\n");
    return 0;
}
