// The Workshop's one session and a launch's wait on it, with a shell script for fumarole that
// writes down what it is asked.
#include "app/workshop_service.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "app/workshop_launch.hpp"
#include "app/workshop_refresh.hpp"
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
    std::vector<std::string> lines;
    std::vector<std::string> said;
    app::WorkshopLaunch launch;
    library::Game game;

    explicit World(const fs::path& root, const std::string& name)
        : dir{root / name}, service{(dir / "fumarole").string(),
                                    [](std::uint32_t) {
                                        return std::string{"Hello Neighbor"};
                                    }},
          launch{service, app::WorkshopLaunch::Hooks{
                              .play =
                                  [this](const library::Game& started, const app::LaunchRequest&) {
                                      played.push_back(started.id);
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

void aLaunchChecksNothing(const fs::path& root) {
    World world{root, "launch"};
    expect(!world.launch.begin(world.game, {}), "with nothing coming down the game starts at once");
    expect(world.asked().empty(), "and Steam is not asked");
}

void aLaunchWaitsForItemsOnTheirWay(const fs::path& root) {
    World world{root, "on-the-way"};
    world.service.sync(7);
    library::Game other = world.game;
    other.fromFumarole = false;
    expect(!world.launch.begin(other, {}), "a game the Steam client starts never waits");
    expect(world.launch.begin(world.game, {}) && world.launch.holds("steam:7"), "it waits");
    world.until(
        [&world] {
            return !world.played.empty();
        },
        "it starts once they are here");
    expect(world.said.empty(), "with nothing to say");
}

void aFailedSyncStillStarts(const fs::path& root) {
    World world{root, "failed"};
    world.flag("refuse");
    world.service.sync(7);
    expect(world.launch.begin(world.game, {}), "it waits");
    world.until(
        [&world] {
            return !world.played.empty();
        },
        "a sync Steam refuses does not stop the launch");
    expect(world.said.size() == 1, "and the player is told");
}

void cancelLeavesTheDownload(const fs::path& root) {
    World world{root, "cancel"};
    world.flag("slow");
    world.service.sync(7);
    expect(world.launch.begin(world.game, {}), "it waits");
    world.until(
        [&world] {
            return !world.lines.empty() && world.lines.back() == "Downloading Hugs…";
        },
        "the launch card says what downloads");
    world.launch.cancel();
    world.launch.service();
    expect(world.played.empty() && world.service.jobs().get().at(7).active(),
           "the game does not start and the items still come");
    world.service.stop();
}

/// How often `world`'s Steam was asked to bring the items.
std::ptrdiff_t syncs(const World& world) {
    return std::ranges::count(world.asked(), R"(["sync","7"])");
}

void itemsAreKeptCurrentInTheBackground(const fs::path& root) {
    World world{root, "background"};
    app::WorkshopRefresh refresh{world.service, world.dir, [] {
                                     return std::vector<std::uint32_t>{7};
                                 }};
    WorkshopService::Clock::time_point now = WorkshopService::Clock::now();
    refresh.service(now, true);
    expect(!world.service.jobs().get().contains(7), "a record of today is left alone");

    fs::last_write_time(world.dir / "workshop" / "7" / "items.vdf",
                        fs::file_time_type::clock::now() - std::chrono::hours{25});
    now += app::WorkshopRefresh::lookEvery;
    refresh.service(now, false);
    expect(!world.service.jobs().get().contains(7), "nothing downloads while a game runs");
    refresh.service(now, true);
    const auto ended = [&world] {
        return world.service.jobs().get().at(7).ended.has_value();
    };
    world.until(ended, "a day later its items are brought");
    now += app::WorkshopRefresh::lookEvery;
    refresh.service(now, true);
    expect(!world.service.jobs().get().at(7).running && syncs(world) == 1, "once");

    refresh.played(7);
    refresh.service(now, true);
    expect(world.service.jobs().get().at(7).running, "and again after the game was played");
    world.until(ended, "which ends too");
}

void aRefusedSignInIsNotRepeated(const fs::path& root) {
    World world{root, "refused-background"};
    world.flag("refuse");
    fs::create_directories(world.dir / "workshop" / "8");
    for (const char* app : {"7", "8"}) {
        const fs::path record = world.dir / "workshop" / app / "items.vdf";
        std::ofstream{record} << "x";
        fs::last_write_time(record, fs::file_time_type::clock::now() - std::chrono::hours{25});
    }
    app::WorkshopRefresh refresh{world.service, world.dir, [] {
                                     return std::vector<std::uint32_t>{7, 8};
                                 }};
    WorkshopService::Clock::time_point now = WorkshopService::Clock::now();
    refresh.service(now, true);
    world.until(
        [&world] {
            return world.service.jobs().get().at(7).ended.has_value();
        },
        "Steam refuses the first");
    refresh.service(now, true);
    refresh.service(now + app::WorkshopRefresh::lookEvery, true);
    expect(!world.service.jobs().get().contains(8), "the other game does not sign in again");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "workshop"};
    oneSessionAnswersInOrder(scratch.path());
    aRefusalIsInThePlayersWords(scratch.path());
    aLaunchChecksNothing(scratch.path());
    aLaunchWaitsForItemsOnTheirWay(scratch.path());
    aFailedSyncStillStarts(scratch.path());
    cancelLeavesTheDownload(scratch.path());
    itemsAreKeptCurrentInTheBackground(scratch.path());
    aRefusedSignInIsNotRepeated(scratch.path());
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
