// Updates: `Installs` routes an update to its store's updater (`legendary update`, `gogdl update`
// over the recorded install, Steam's ResumeAppUpdate), the GOG build gogdl leaves is recorded, and
// an update is refused as an uninstall is and shares the one-at-a-time rule.
#include "installs.hpp"
#include "steam_update_job.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "library/gog_installs.hpp"
#include "library/gog_token.hpp"
#include "support/fake_steam.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using opensu::app::GogInstallJob;
using opensu::app::InstallJob;
using opensu::app::Installs;
using opensu::app::SteamUpdateJob;
using opensu::library::Game;
using opensu::library::Source;
using opensu::library::gog::Installed;
using opensu::library::gog::InstallRecords;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

fs::path writeStub(const fs::path& path, const std::string& body) {
    fs::create_directories(path.parent_path());
    std::ofstream{path} << "#!/bin/sh\n" << body;
    fs::permissions(path, fs::perms::owner_all);
    return path;
}

std::string line(const fs::path& file, int index) {
    std::ifstream in{file};
    std::string text;
    for (int at = 0; at <= index; ++at) {
        if (!std::getline(in, text)) {
            return {};
        }
    }
    return text;
}

template <typename Jobs> InstallJob::Report finish(Jobs& jobs) {
    const Clock::time_point until = Clock::now() + std::chrono::seconds{20};
    while (Clock::now() < until) {
        if (std::optional<InstallJob::Report> report = jobs.take(); report && report->finished) {
            return *report;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    expect(false, "the job finished in time");
    return {};
}

opensu::steam::Client stoppedSteam(const fs::path& dir) {
    return opensu::steam::Client{
        opensu::steam::Client::Options{.home = dir / "home",
                                       .executablePath = {},
                                       .session = "update-test",
                                       .steamRoots = {},
                                       .containment = opensu::launch::chooseContainment()}};
}

Game updatable(Source source, const std::string& id, const std::string& title) {
    Game made;
    made.id = std::string{opensu::library::label(source)} + ":" + id;
    made.source = source;
    made.sourceId = id;
    made.title = title;
    made.installed = true;
    made.updateAvailable = true;
    return made;
}

Installs::Folders noFolders() {
    return [](Source) -> std::optional<fs::path> {
        return std::nullopt;
    };
}

void testEpic(const fs::path& dir) {
    opensu::steam::Client steam{stoppedSteam(dir)};
    const fs::path legendary =
        writeStub(dir / "legendary", R"(echo "$@" >> ')" + (dir / "calls").string() + R"('
echo "[DLManager] INFO: = Progress: 50.00% (2/4), Running for 00:00:01, ETA: 00:00:01" >&2
sleep 0.3
exit 0
)");
    std::string playing;
    std::string copying;
    Installs installs{steam,
                      legendary.string(),
                      GogInstallJob::Options{.dataDir = dir / "data"},
                      std::string{},
                      noFolders(),
                      [](const Game&) {
                          return false;
                      },
                      [&playing](const Game& game) {
                          return game.id == playing;
                      },
                      [&copying](const Game& game) {
                          return game.id == copying;
                      }};
    const Game fortnite = updatable(Source::Epic, "Fortnite", "Fortnite");

    Game rom = fortnite;
    rom.source = Source::Rom;
    expect(installs.update(rom) == OPENSU_DISPLAY_NAME " doesn't update ROMs.",
           "a ROM is never updated");
    Game absent = fortnite;
    absent.installed = false;
    expect(installs.update(absent) == "Fortnite isn't installed.",
           "a game that is not installed is not updated");
    playing = fortnite.id;
    expect(installs.update(fortnite) == "Fortnite is running." && !installs.running(),
           "a game that runs is not updated");
    playing.clear();
    Game current = fortnite;
    current.updateAvailable = false;
    expect(installs.update(current) == "Fortnite is up to date.",
           "a game with no update known is not updated");

    expect(installs.update(fortnite).empty(), "the update starts");
    const std::optional<Installs::Status> status = installs.status();
    expect(status && status->work == Installs::Work::Update && status->store == Source::Epic &&
               status->job.appId == "Fortnite",
           "its state says it is an Epic update");
    Game other = updatable(Source::Epic, "Other", "Other");
    other.installed = false;
    copying = other.id;
    expect(installs.start(other) == "It is being copied from another device." &&
               installs.waiting().empty(),
           "a game a paired openSU's copy is bringing is not installed as well");
    copying.clear();
    expect(installs.start(other).empty(), "an install asked for while an update runs waits");
    Game third = updatable(Source::Epic, "Third", "Third");
    third.installed = false;
    expect(installs.start(third).empty() && installs.remove(Source::Epic, "Third"),
           "a waiting install can be taken off the queue");
    expect(installs.uninstall(fortnite).empty() && installs.update(fortnite).empty(),
           "a game under way takes no second job");
    expect(installs.waiting() == std::vector<Installs::Waiting>{{.store = Source::Epic,
                                                                 .work = Installs::Work::Install,
                                                                 .id = "Other",
                                                                 .title = "Other"}},
           "only the install waits, after the update");
    expect(installs.underWay(other) && installs.underWay(fortnite) && !installs.underWay(third),
           "the running and the waiting game are under way");
    const InstallJob::Report end = finish(installs);
    expect(end.failure.empty() && !end.cancelled, "the update ends done");
    expect(line(dir / "calls", 0) == "update Fortnite --update-only -y --skip-sdl",
           "it runs `legendary update <app> --update-only -y --skip-sdl`");

    expect(finish(installs).failure.empty() && installs.waiting().empty(),
           "the waiting install runs after it and ends");
    expect(line(dir / "calls", 1) == "install Other -y --skip-sdl",
           "the next install is an install again");
}

template <typename Ready> bool waits(const Ready& ready) {
    const Clock::time_point until = Clock::now() + std::chrono::seconds{20};
    while (!ready()) {
        if (Clock::now() > until) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    return true;
}

void testPause(const fs::path& dir) {
    opensu::steam::Client steam{stoppedSteam(dir)};
    const fs::path folder = dir / "games" / "Long Game";
    // Logs as legendary does: the folder, then the interrupted download it goes on with.
    const fs::path legendary = writeStub(dir / "legendary", "folder='" + folder.string() + R"sh('
echo "[cli] INFO: Install path: $folder" >&2
if [ -e "$folder/part" ]; then
    echo "[cli] INFO: Found previously interrupted download." >&2
fi
sleep 0.2
mkdir -p "$folder"
echo x >> "$folder/part"
echo "[DLManager] INFO: = Progress: 50.00% (2/4), Running for 00:00:01, ETA: 00:00:01" >&2
exec sleep 60
)sh");
    const auto never = [](const Game&) {
        return false;
    };
    Installs installs{steam,
                      legendary.string(),
                      GogInstallJob::Options{.dataDir = dir / "data"},
                      std::string{},
                      noFolders(),
                      never,
                      never,
                      never};
    Game game = updatable(Source::Epic, "Long", "Long Game");
    game.installed = false;
    const auto measured = [&installs] {
        const std::optional<Installs::Status> status = installs.status();
        return status && status->job.phase == InstallJob::Phase::Running && status->job.fraction;
    };
    expect(installs.start(game).empty() && waits(measured), "a long install starts");
    const std::optional<Installs::Status> running = installs.status();
    expect(running && running->pausable, "an Epic install can be paused");
    installs.pause();
    const InstallJob::Report end = finish(installs);
    expect(end.paused && end.failure.empty() && !end.cancelled && !installs.running(),
           "a paused install ends paused");
    const std::vector<Installs::Paused> held = installs.paused();
    expect(held.size() == 1 && held.front().job.id == "Long" &&
               held.front().status.fraction == 0.5 && fs::exists(folder / "part"),
           "it is kept with how far it was, and its files stay");

    expect(installs.resume(Source::Epic, "Long").empty() && installs.paused().empty() &&
               waits(measured),
           "a paused install goes on");
    installs.pause();
    expect(finish(installs).paused, "and can be paused again");
    installs.cancelPaused(Source::Epic, "Long");
    expect(finish(installs).cancelled && installs.paused().empty() && !fs::exists(folder),
           "cancelling a paused install deletes what it downloaded");

    expect(installs.start(game).empty() && waits(measured), "the install starts anew");
    installs.cancel();
    expect(finish(installs).cancelled && !fs::exists(folder),
           "cancelling a running install deletes what it downloaded");

    fs::create_directories(folder);
    std::ofstream{folder / "mine"} << "kept";
    expect(installs.start(game).empty() && waits(measured),
           "it starts into a folder there already");
    installs.cancel();
    expect(finish(installs).cancelled && fs::exists(folder / "mine"),
           "a folder the install did not make is not deleted");
}

/// A fake gogdl: `download` makes the game folder with a goggame file, `update` records its
/// arguments and rewrites the goggame file with a newer build.
fs::path writeGogdl(const fs::path& dir) {
    return writeStub(dir / "gogdl", R"sh(auth=""
if [ "$1" = "--auth-config-path" ]; then auth="$2"; shift 2; fi
grep -q '"access_token":"ACCESS-1"' "$auth" || { echo "[AUTH] ERROR: no token" >&2; exit 3; }
command="$1"
id="$2"
all="$*"
platform=""
while [ "$1" != "--path" ]; do
    if [ "$1" = "--platform" ]; then platform="$2"; fi
    shift
done
path="$2"
case "$command" in
download)
    mkdir -p "$path/Game $id"
    if [ "$platform" = linux ]; then
        printf 'Game %s\nB-%s\n' "$id" "$id" > "$path/Game $id/gameinfo"
    else
        echo '{"buildId":"B-'"$id"'","gameId":"'"$id"'","rootGameId":"'"$id"'"}' > "$path/Game $id/goggame-$id.info"
    fi
    ;;
update)
    echo "$all" > "$path/../../../update-args"
    echo '{"buildId":"NEW","gameId":"'"$id"'","rootGameId":"'"$id"'"}' > "$path/goggame-$id.info"
    ;;
*) exit 9 ;;
esac
exit 0
)sh");
}

void testGog(const fs::path& dir) {
    opensu::steam::Client steam{stoppedSteam(dir)};
    const fs::path data = dir / "data";
    fs::create_directories(data);
    opensu::library::gog::TokenStore::under(data).save(
        opensu::library::gog::Token{"ACCESS-1", "REFRESH-1", "4242", 4'000'000'000});
    const fs::path gogdl = writeGogdl(dir / "bin");
    Installs installs{steam,
                      "legendary",
                      GogInstallJob::Options{.dataDir = data, .gogdl = gogdl.string()},
                      std::string{},
                      noFolders(),
                      [](const Game&) {
                          return false;
                      },
                      [](const Game&) {
                          return false;
                      },
                      [](const Game&) {
                          return false;
                      }};
    const InstallRecords records{data / "gog-installs.json"};

    Game eight = updatable(Source::Gog, "8", "Eight");
    eight.installed = false;
    eight.builds = {.windows = true, .linuxNative = true, .mac = true};
    expect(installs.start(eight).empty() && finish(installs).failure.empty(), "a GOG install ends");
    const std::optional<Installed> installed = records.find("8");
    expect(installed && installed->build == "B-8",
           "an install records the build gogdl left in the game's folder");

    expect(installs.update(updatable(Source::Gog, "7", "Seven")) == OPENSU_DISPLAY_NAME
               " has no record of the GOG install.",
           "a GOG game with no record is not updated");
    const fs::path seven = data / "gog-games/7/Seven";
    fs::create_directories(seven);
    std::ofstream{seven / "goggame-7.info"} << R"({"buildId":"OLD","gameId":"7"})";
    records.add("7", Installed{.path = seven, .platform = "windows", .build = "OLD"});
    expect(installs.update(updatable(Source::Gog, "7", "Seven")).empty(), "the update starts");
    const InstallJob::Report end = finish(installs);
    expect(end.failure.empty(), "the update ends done");
    expect(line(data / "update-args", 0) == "update 7 --platform windows --path " + seven.string(),
           "it runs `gogdl update` on the recorded folder and platform");
    const std::optional<Installed> updated = records.find("7");
    expect(updated && updated->path == seven && updated->platform == "windows" &&
               updated->build == "NEW",
           "the record keeps its folder and takes the new build");
    expect(!fs::exists(data / "gogdl-auth.json"), "the token file is gone afterwards");
}

void testSteam(const fs::path& dir) {
    opensu::steam::Client stopped{stoppedSteam(dir)};
    Installs installs{stopped,
                      "legendary",
                      GogInstallJob::Options{.dataDir = dir / "data"},
                      std::string{},
                      noFolders(),
                      [](const Game&) {
                          return false;
                      },
                      [](const Game&) {
                          return false;
                      },
                      [](const Game&) {
                          return false;
                      }};
    expect(installs.update(updatable(Source::Steam, "1628350", "Deep Game")) ==
                   "Steam isn't running." &&
               !installs.running(),
           "a Steam update is refused while Steam is not running");

    opensu::test::FakeSteam fake{[](const std::string&) {
        return nlohmann::json{};
    }};
    opensu::steam::DevTools devTools{fake.port()};
    opensu::steam::DownloadControl control{devTools};
    std::atomic<bool> ready{true};
    std::atomic<int> looks{0};
    using Look = SteamUpdateJob::Look;
    using opensu::library::steam::AppUpdate;
    // What each look finds; the last one stays.
    std::vector<Look> found;
    SteamUpdateJob job{
        SteamUpdateJob::Hooks{.ready =
                                  [&ready] {
                                      return ready.load();
                                  },
                              .look =
                                  [&looks, &found](const std::string&) {
                                      const auto at = static_cast<std::size_t>(looks++);
                                      return found.at(std::min(at, found.size() - 1));
                                  }},
        control,
        opensu::app::SteamUpdatePace{.poll = std::chrono::milliseconds{1},
                                     .dropped = std::chrono::milliseconds{40}}};
    const auto run = [&](std::vector<Look> finds) {
        found = std::move(finds);
        looks = 0;
        expect(job.start("1628350", "Deep Game"), "a Steam update starts");
        return finish(job);
    };
    const AppUpdate pending{.pending = true};
    const InstallJob::Report end = run({Look{{}, pending}, Look{0.0, pending}, Look{0.5, pending},
                                        Look{{}, pending}, Look{{}, AppUpdate{}}});
    expect(end.failure.empty() && looks == 5, "it ends once Steam has applied the update");
    expect(fake.calls().back() == "SteamClient.Downloads.ResumeAppUpdate(1628350, \"0\")",
           "it starts the update as Steam's own Update button does");
    expect(run({Look{{}, AppUpdate{}}}).failure.empty(),
           "an update Steam applied meanwhile ends well");
    expect(run({Look{0.1, pending}, Look{{}, AppUpdate{.pending = true, .result = 8}}})
               .failure.starts_with("this Steam account has no licence for it"),
           "one Steam drops for a missing key says the account has no licence");
    expect(run({Look{{}, pending}}).failure == "Steam took it off its download queue",
           "one Steam drops without a reason says so");
    expect(run({Look{}}).failure == "Steam no longer has it installed", "a game gone is a failure");

    ready = false;
    const std::size_t calls = fake.calls().size();
    expect(job.start("1628350", "Deep Game") && finish(job).failure == "Steam is not running" &&
               fake.calls().size() == calls,
           "without Steam it fails and asks nothing");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "update-job"};
    testEpic(scratch.path() / "epic");
    testPause(scratch.path() / "pause");
    testGog(scratch.path() / "gog");
    testSteam(scratch.path() / "steam");
    std::printf("update_job: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
