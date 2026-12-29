// The Workshop's one session and a launch's wait on it, with a shell script for fumarole that
// writes down what it is asked.
#include "app/workshop_service.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "app/workshop_launch.hpp"
#include "library/fumarole_installs.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
namespace app = opensu::app;
namespace library = opensu::library;
namespace workshop = opensu::library::fumarole::workshop;
using app::WorkshopService;

int failures = 0;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAILED: %s\n", what);
        ++failures;
    }
}

constexpr const char* fumarole = R"(#!/bin/sh
here=$(dirname "$0")
echo start >> "$here/asked"
items() { echo "{\"event\":\"items\",\"app_id\":7,\"page\":1,\"total\":1,\"items\":[$1]}"; }
while IFS= read -r line; do
  echo "$line" >> "$here/asked"
  case "$line" in
    '["installed'*) if [ -e "$here/none" ]; then items; else items '{"id":"5","title":"Hugs","subscribed":true,"state":"missing"}'; fi;;
    '["list'*) [ -e "$here/refuse" ] && exit 75; items '{"id":"5","title":"Hugs","subscribed":true}';;
    '["sync'*) [ -e "$here/refuse" ] && exit 75
      echo '{"event":"changed","app_id":7,"subscribed":[],"unsubscribed":[]}'
      echo '{"event":"progress","app_id":7,"item":"5","title":"Hugs","bytes_done":1,"bytes_total":4,"bytes_per_second":1}'
      [ -e "$here/slow" ] || echo '{"event":"synced","app_id":7,"downloaded":["5"],"removed":[],"failed":[],"stopped":false,"again":false,"error":""}';;
    '["stop"]') echo '{"event":"synced","app_id":7,"downloaded":[],"removed":[],"failed":[],"stopped":true,"again":false,"error":""}';;
  esac
done
echo end >> "$here/asked"
)";

struct World {
    fs::path dir;
    WorkshopService service;
    std::vector<std::string> played;
    std::vector<std::string> args;
    std::vector<std::string> lines;
    std::vector<std::string> said;
    app::LaunchMailbox mailbox;
    app::WorkshopLaunch launch;
    library::Game game;

    explicit World(const fs::path& root, const std::string& name)
        : dir{root / name}, service{(dir / "fumarole").string(),
                                    [](std::uint32_t) {
                                        return std::string{"Hello Neighbor"};
                                    }},
          launch{service, mailbox, dir,
                 app::WorkshopLaunch::Hooks{
                     .play =
                         [this](const library::Game& started, const app::LaunchRequest&) {
                             played.push_back(started.id);
                             args = started.launch.args;
                         },
                     .show =
                         [](const library::Game&) {
                         },
                     .update =
                         [this](std::string line, std::optional<double>) {
                             lines.push_back(std::move(line));
                         },
                     .say =
                         [this](const std::string& text) {
                             said.push_back(text);
                         }}} {
        fs::create_directories(dir / "workshop" / "7");
        std::ofstream{dir / "workshop" / "7" / "items.vdf"} << "x";
        std::ofstream{dir / "fumarole"} << fumarole;
        fs::permissions(dir / "fumarole", fs::perms::owner_all);
        game.id = "steam:7";
        game.source = library::Source::Steam;
        game.sourceId = "7";
        game.fromFumarole = true;
    }

    void flag(const char* name) const {
        std::ofstream{dir / name} << "";
    }
    void until(const std::function<bool()>& done, const char* what) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds{20};
        while (!done() && std::chrono::steady_clock::now() < end) {
            service.service();
            launch.service();
            std::this_thread::sleep_for(std::chrono::milliseconds{5});
        }
        expect(done(), what);
    }
    std::vector<std::string> asked() const {
        std::ifstream in{dir / "asked"};
        std::vector<std::string> all;
        for (std::string line; std::getline(in, line);) {
            all.push_back(line);
        }
        return all;
    }
};

void oneSessionAnswersInOrder(const fs::path& root) {
    World world{root, "order"};
    std::vector<std::string> answers;
    const auto hear = [&answers](const char* name) {
        return [&answers, name](const WorkshopService::Answer& answer) {
            answers.emplace_back(std::holds_alternative<workshop::Items>(answer) ? name : "error");
        };
    };
    world.service.keep(true);
    world.service.ask({"installed", "7"}, hear("installed"));
    world.service.ask({"list", "7"}, hear("list"));
    world.until(
        [&answers] {
            return answers.size() == 2;
        },
        "both are answered");
    expect(answers == std::vector<std::string>{"installed", "list"}, "in the order asked");
    world.service.sync(7);
    world.until(
        [&world] {
            const auto job = world.service.jobs().get().find(7);
            return job != world.service.jobs().get().end() && job->second.ended.has_value();
        },
        "a sync ends");
    const std::vector<app::CopyLook> rows = world.service.downloads();
    expect(rows.size() == 1 && rows[0].title == "Hello Neighbor" &&
               rows[0].state == app::DownloadState::Finished && rows[0].total == 4,
           "Downloads lists it");
    world.service.keep(false);
    world.until(
        [&world] {
            const std::vector<std::string> asked = world.asked();
            return !asked.empty() && asked.back() == "end";
        },
        "the session ends once the page closed");
    expect(std::ranges::count(world.asked(), "start") == 1, "one session served it all");
}

void aRefusalIsInThePlayersWords(const fs::path& root) {
    World world{root, "refused"};
    world.flag("refuse");
    std::string why;
    world.service.keep(true);
    world.service.ask({"list", "7"}, [&why](const WorkshopService::Answer& answer) {
        why = std::get<workshop::Error>(answer).message;
    });
    world.until(
        [&why] {
            return !why.empty();
        },
        "a refused sign-in answers");
    expect(why == library::fumarole::signInsRefusedWords, "with what the player can do");
}

void aLaunchWaitsForItsItems(const fs::path& root) {
    World world{root, "launch"};
    expect(world.launch.begin(world.game, {}) && world.launch.holds("steam:7"),
           "a game with items waits");
    world.until(
        [&world] {
            return !world.played.empty();
        },
        "it starts once they are here");
    expect(world.said.empty() && std::ranges::count(world.asked(), R"(["sync","7"])") == 1,
           "after one sync");
    expect(!world.launch.begin(world.game, {}), "and again at once a moment later");
    library::Game other = world.game;
    other.fromFumarole = false;
    expect(!world.launch.begin(other, {}), "a game the Steam client starts never waits");
}

/// A world whose game starts with or without its mods, held and asking which.
void askWhichWay(World& world) {
    world.game.launch.args = {"launch", "7"};
    world.game.routes = {{.label = "Play Slay the Spire", .pick = {"--option", "0"}},
                         {.label = "Play With Mods", .pick = {"--option", "1"}}};
    expect(world.launch.begin(world.game, {}), "a game with items is held");
    world.until(
        [&world] {
            return world.mailbox.openQuestion().has_value();
        },
        "the player is asked how it starts");
    expect(world.played.empty() && std::ranges::count(world.asked(), R"(["sync","7"])") == 0,
           "before anything downloads");
}

void aLaunchWithoutModsDownloadsNone(const fs::path& root) {
    World world{root, "without-mods"};
    askWhichWay(world);
    world.mailbox.answer("steam:7", {.value = "0"});
    world.until(
        [&world] {
            return !world.played.empty();
        },
        "it starts");
    expect(std::ranges::count(world.asked(), R"(["sync","7"])") == 0, "with no mod downloaded");
    expect(world.args == std::vector<std::string>{"launch", "7", "--option", "0"},
           "the way the player picked");
}

void aLaunchWithModsBringsThemFirst(const fs::path& root) {
    World world{root, "with-mods"};
    askWhichWay(world);
    world.mailbox.answer("steam:7", {.value = "1"});
    world.until(
        [&world] {
            return !world.played.empty();
        },
        "it starts");
    expect(std::ranges::count(world.asked(), R"(["sync","7"])") == 1 &&
               world.args == std::vector<std::string>{"launch", "7", "--option", "1"},
           "with its mods brought up to date");
}

void cancellingTheQuestionStartsNothing(const fs::path& root) {
    World world{root, "cancelled-question"};
    askWhichWay(world);
    world.mailbox.answer("steam:7", {});
    world.until(
        [&world] {
            return !world.launch.waiting();
        },
        "the start is let go");
    expect(world.played.empty(), "and the game does not start");
}

void aLaunchWithoutItemsCostsNoSignIn(const fs::path& root) {
    World world{root, "none-left"};
    world.flag("none");
    expect(world.launch.begin(world.game, {}), "a record is looked at");
    world.until(
        [&world] {
            return !world.played.empty();
        },
        "the game starts");
    expect(std::ranges::count(world.asked(), R"(["sync","7"])") == 0, "with no sync");
}

void aFailedSyncStillStarts(const fs::path& root) {
    World world{root, "failed"};
    world.flag("refuse");
    expect(world.launch.begin(world.game, {}), "it waits");
    world.until(
        [&world] {
            return !world.played.empty();
        },
        "a sync Steam refuses does not stop the launch");
    expect(world.said.size() == 1, "and the player is told");
}

void cancelStopsTheDownload(const fs::path& root) {
    World world{root, "cancel"};
    world.flag("slow");
    expect(world.launch.begin(world.game, {}), "it waits");
    world.until(
        [&world] {
            return !world.lines.empty() && world.lines.back() == "Downloading Hugs…";
        },
        "the launch card says what downloads");
    world.launch.cancel();
    expect(!world.service.jobs().get().at(7).active() && world.service.downloads().empty(),
           "it reads stopped at once");
    world.until(
        [&world] {
            return !world.service.jobs().get().at(7).running;
        },
        "the download stops");
    expect(world.played.empty() && world.service.downloads().empty(),
           "the game does not start and Downloads lists nothing live");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "workshop"};
    oneSessionAnswersInOrder(scratch.path());
    aRefusalIsInThePlayersWords(scratch.path());
    aLaunchWaitsForItsItems(scratch.path());
    aLaunchWithoutModsDownloadsNone(scratch.path());
    aLaunchWithModsBringsThemFirst(scratch.path());
    cancellingTheQuestionStartsNothing(scratch.path());
    aLaunchWithoutItemsCostsNoSignIn(scratch.path());
    aFailedSyncStillStarts(scratch.path());
    cancelStopsTheDownload(scratch.path());
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
