// Install jobs: the store-neutral job's report handling through a fake installer, the Epic and GOG
// jobs against stub `legendary` and `gogdl` programs, and which stores install.
#include "epic_install_job.hpp"
#include "fumarole_install_job.hpp"
#include "gog_install_job.hpp"
#include "install_job.hpp"
#include "installs.hpp"

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include <signal.h>
#include <sys/stat.h>

#include "library/gog_installs.hpp"
#include "library/gog_token.hpp"
#include "library/store_builds.hpp"
#include "support/gog_content_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using opensu::app::EpicInstallJob;
using opensu::app::FumaroleInstallJob;
using opensu::app::GogInstallJob;
using opensu::app::InstallJob;
using opensu::app::Installs;
using opensu::library::Source;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

/// The refusal of a GOG install with no build this OS takes.
std::string noGogBuild() {
    return "GOG lists no " + std::string{opensu::library::gogPlatformsText} + " build of this game";
}

/// The reports of a job until it finishes, in order, as the loop would take them.
std::vector<InstallJob::Report> drain(InstallJob& job) {
    std::vector<InstallJob::Report> reports;
    const Clock::time_point until = Clock::now() + std::chrono::seconds{20};
    while (Clock::now() < until) {
        if (std::optional<InstallJob::Report> report = job.take()) {
            reports.push_back(*report);
            if (report->finished) {
                return reports;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    expect(false, "the job finished in time");
    return reports;
}

/// An installer that asks for a licence, then finishes as the player answered.
class Asking final : public InstallJob {
  public:
    ~Asking() {
        halt();
    }

  private:
    void run(const std::stop_token& stop, const std::string& appId) override {
        Report asking;
        asking.line = "asking about " + appId;
        asking.licence = true;
        post(asking);
        const std::optional<bool> answer = awaitDecision(stop);
        if (!answer) {
            return;
        }
        Report done;
        done.finished = true;
        if (!*answer) {
            done.failure = "the licence agreement was declined";
        }
        post(done);
    }
};

void testJobLifecycle() {
    Asking job;
    expect(!job.running() && !job.take(), "an idle job has nothing to say");
    expect(job.start("game", "A Game"), "an idle job starts");
    expect(job.running() && job.title() == "A Game", "it runs under its title");
    expect(!job.start("other", "Other"), "a second start is refused while one runs");

    const Clock::time_point until = Clock::now() + std::chrono::seconds{20};
    std::optional<InstallJob::Report> asked;
    while (!asked && Clock::now() < until) {
        asked = job.take();
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    expect(asked && asked->licence && asked->line == "asking about game",
           "a licence question reaches the loop");
    expect(!job.take(), "a report is taken once");
    job.decide(true);
    const std::vector<InstallJob::Report> rest = drain(job);
    expect(rest.back().finished && rest.back().failure.empty(), "an accepted licence finishes");
    expect(!job.running(), "a job is over once its last report is taken");
    expect(job.title() == "A Game", "the title is kept");

    expect(job.start("again", "Again"), "a finished job starts again");
    while (!job.take()) {
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    job.decide(false);
    expect(drain(job).back().failure == "the licence agreement was declined",
           "a declined licence fails the job");
}

void testStoppedJob() {
    {
        Asking job;
        expect(job.start("game", "A Game"), "it starts");
        std::this_thread::sleep_for(std::chrono::milliseconds{50});
    }
    expect(true, "a job waiting on the player is stopped and joined when it goes");
}

/// The job's state, which it has once started.
InstallJob::Status statusOf(const InstallJob& job) {
    const std::optional<InstallJob::Status> status = job.status();
    if (!status) {
        std::fprintf(stderr, "FAIL: a started job has a state\n");
        std::exit(1);
    }
    return *status;
}

/// Takes reports until the job's state reaches `phase`.
bool reaches(InstallJob& job, InstallJob::Phase phase) {
    const Clock::time_point until = Clock::now() + std::chrono::seconds{20};
    while (Clock::now() < until) {
        const std::optional<InstallJob::Status> status = job.status();
        if (status && status->phase == phase) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    return false;
}

void testCancelWhileAsking() {
    Asking job;
    expect(!job.status(), "a job never started has no state");
    job.cancel();
    expect(!job.running() && !job.take(), "cancelling an idle job does nothing");

    expect(job.start("game", "A Game"), "it starts");
    expect(reaches(job, InstallJob::Phase::Licence), "it waits on the licence");
    const std::optional<InstallJob::Status> asking = job.status();
    expect(asking && asking->serial == 1 && asking->appId == "game" && asking->title == "A Game" &&
               asking->line == "asking about game",
           "the state names the install and its latest line");
    job.cancel();
    const std::vector<InstallJob::Report> reports = drain(job);
    expect(reports.back().finished && reports.back().cancelled && reports.back().failure.empty(),
           "a cancelled job ends with a cancelled report");
    expect(statusOf(job).phase == InstallJob::Phase::Cancelled && !job.running(),
           "and stays cancelled once it is over");
    job.cancel();
    expect(!job.take(), "cancelling an ended job does nothing");

    expect(job.start("next", "Next"), "a cancelled job starts again");
    expect(statusOf(job).serial == 2 && reaches(job, InstallJob::Phase::Licence),
           "a new start is a new install");
    job.decide(true);
    expect(drain(job).back().failure.empty() && statusOf(job).phase == InstallJob::Phase::Done,
           "the next install is not cancelled");
}

fs::path writeStub(const fs::path& path, const std::string& body) {
    fs::create_directories(path.parent_path());
    std::ofstream{path} << "#!/bin/sh\n" << body;
    fs::permissions(path, fs::perms::owner_all);
    return path;
}

std::string firstLine(const fs::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

void testEpic(const fs::path& dir) {
    // Records its arguments, then logs as legendary does: install details, progress, a summary.
    const fs::path ok =
        writeStub(dir / "legendary-ok", R"(echo "$@" > ')" + (dir / "args").string() +
                                            R"('
echo "[cli] INFO: Install size: 2048.00 MiB" >&2
echo "[DLManager] INFO: = Progress: 0.00% (0/4096), Running for 00:00:00, ETA: 00:00:00" >&2
echo "[DLManager] INFO:  - Downloaded: 0.00 MiB, Written: 0.00 MiB" >&2
echo "[DLManager] INFO: = Progress: 12.34% (505/4096), Running for 00:00:10, ETA: 00:01:11" >&2
echo "[DLManager] INFO: = Progress: 100.00% (4096/4096), Running for 00:01:20, ETA: 00:00:00" >&2
exit 0
)");
    EpicInstallJob job{ok.string()};
    expect(job.start("Fortnite", "Fortnite"), "an Epic install starts");
    const std::vector<InstallJob::Report> reports = drain(job);
    expect(reports.back().finished && reports.back().failure.empty(), "it finishes installed");
    std::ifstream args{dir / "args"};
    std::string line;
    std::getline(args, line);
    expect(line == "install Fortnite -y --skip-sdl", "it runs `legendary install <app> -y`");

    EpicInstallJob placed{ok.string()};
    placed.setFolder(dir / "epic-games");
    expect(placed.start("Fortnite", "Fortnite"), "an Epic install into a folder starts");
    expect(drain(placed).back().failure.empty(), "it finishes installed");
    expect(firstLine(dir / "args") ==
               "install Fortnite -y --skip-sdl --base-path " + (dir / "epic-games").string(),
           "legendary installs under the folder it is given");
    // Reports are latest-wins, so only the last of a fast burst is guaranteed to be seen.
    for (const InstallJob::Report& report : reports) {
        if (report.fraction) {
            expect(report.line.find('%') != std::string::npos, "a measured line shows its percent");
            expect(!report.licence, "an Epic install never asks about a licence");
        }
    }

    // A slow stub, so each progress report is taken as it comes.
    const fs::path slow = writeStub(dir / "legendary-slow", R"(sleep 0.3
echo "[DLManager] INFO: = Progress: 12.34% (505/4096), Running for 00:00:10, ETA: 00:01:11" >&2
sleep 0.3
echo "[DLManager] INFO: = Progress: 50.00% (2048/4096), Running for 00:00:20, ETA: 00:00:20" >&2
sleep 0.3
)");
    EpicInstallJob slowJob{slow.string()};
    expect(slowJob.start("Game", "Game"), "a slow Epic install starts");
    std::vector<double> seen;
    for (const InstallJob::Report& report : drain(slowJob)) {
        if (report.fraction) {
            seen.push_back(*report.fraction);
        }
    }
    expect(seen.size() == 2 && seen[0] == 0.1234 && seen[1] == 0.5,
           "progress reaches the loop as legendary logs it");

    const fs::path failing =
        writeStub(dir / "legendary-fails",
                  R"(echo "[cli] ERROR: Login failed! Cannot continue with download process." >&2
echo "[cli] CRITICAL: Installation cannot proceed, exiting." >&2
exit 1
)");
    EpicInstallJob failed{failing.string()};
    expect(failed.start("Game", "Game"), "a failing Epic install starts");
    expect(drain(failed).back().failure == "Login failed! Cannot continue with download process.",
           "it fails with legendary's own reason");

    const fs::path silent = writeStub(dir / "legendary-silent", "exit 4\n");
    EpicInstallJob silentJob{silent.string()};
    expect(silentJob.start("Game", "Game"), "a silent failing install starts");
    expect(drain(silentJob).back().failure == "legendary stopped with status 4",
           "without a reason it names the status");

    EpicInstallJob missing{(dir / "missing").string()};
    expect(missing.start("Game", "Game"), "a missing legendary starts");
    expect(drain(missing).back().failure == "legendary is not installed",
           "a missing legendary says so");

    // Dropping a job stops legendary and the processes it started.
    const fs::path forever = writeStub(dir / "legendary-forever", "sleep 60\n");
    const Clock::time_point began = Clock::now();
    {
        EpicInstallJob running{forever.string()};
        expect(running.start("Game", "Game"), "a long Epic install starts");
        std::this_thread::sleep_for(std::chrono::milliseconds{200});
    }
    expect(Clock::now() - began < std::chrono::seconds{10},
           "a job going away does not wait for legendary");

    // The player cancels a download legendary is in the middle of.
    const fs::path busy = writeStub(
        dir / "legendary-busy",
        R"(echo "[DLManager] INFO: = Progress: 42.00% (42/100), Running for 00:00:10, ETA: 00:00:14" >&2
echo $$ > ')" +
            (dir / "busy-pid").string() + R"('
sleep 60
)");
    EpicInstallJob cancelled{busy.string()};
    const Clock::time_point asked = Clock::now();
    expect(cancelled.start("Game", "Game"), "a long Epic install starts");
    const Clock::time_point until = Clock::now() + std::chrono::seconds{20};
    const auto pidWritten = [&dir] {
        return fs::exists(dir / "busy-pid") && !firstLine(dir / "busy-pid").empty();
    };
    while (!(statusOf(cancelled).fraction && pidWritten()) && Clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    expect(statusOf(cancelled).fraction == 0.42, "the state carries legendary's progress");
    cancelled.cancel();
    const InstallJob::Report end = drain(cancelled).back();
    expect(end.cancelled && end.failure.empty() &&
               statusOf(cancelled).phase == InstallJob::Phase::Cancelled,
           "a cancelled Epic install ends cancelled, not failed");
    expect(Clock::now() - asked < std::chrono::seconds{10},
           "the cancel does not wait for legendary");
    const std::string pid = firstLine(dir / "busy-pid");
    expect(!pid.empty() && ::kill(std::stoi(pid), 0) != 0 && errno == ESRCH,
           "legendary is stopped");
}

/// A fake gogdl whose `download` records its arguments and the auth file's mode, makes a game
/// folder and logs progress as gogdl does.
fs::path writeGogdl(const fs::path& dir) {
    return writeStub(dir / "gogdl", R"sh(auth=""
if [ "$1" = "--auth-config-path" ]; then auth="$2"; shift 2; fi
grep -q '"access_token":"ACCESS-1"' "$auth" || { echo "[AUTH] ERROR: no token" >&2; exit 3; }
case "$1" in
download)
    id="$2"
    all="$*"
    while [ "$1" != "--path" ]; do shift; done
    path="$2"
    mkdir -p "$path"
    ls -ln "$auth" | cut -c1-10 > "$path/../../auth-mode"
    echo "$all" > "$path/../../download-args"
    case "$id" in
    full)
        echo "Unable to proceed, Not enough disk space"
        exit 2
        ;;
    esac
    mkdir -p "$path/Game Folder"
    echo "[PROGRESS] INFO: = Progress: 25.00 5/20, Running for: 00:00:01, ETA: 00:00:03" >&2
    sleep 0.3
    echo "[PROGRESS] INFO: = Progress: 100.00 20/20, Running for: 00:00:04, ETA: 00:00:00" >&2
    sleep 0.3
    if [ "$id" = rotate ]; then
        rotated=$(sed 's/REFRESH-1/REFRESH-9/' "$auth")
        printf '%s\n' "$rotated" > "$auth"
    fi
    exit 0
    ;;
esac
exit 9
)sh");
}

fs::path gogData(const fs::path& dir, const char* name) {
    const fs::path data = dir / name;
    fs::create_directories(data);
    opensu::library::gog::TokenStore::under(data).save(
        opensu::library::gog::Token{"ACCESS-1", "REFRESH-1", "4242", 4'000'000'000});
    return data;
}

void testGog(const fs::path& dir) {
    const fs::path gogdl = writeGogdl(dir / "bin");
    using opensu::library::gogOwnPlatform;
    constexpr opensu::library::Game::Builds everyBuild{
        .windows = true, .linuxNative = true, .mac = true};
    const std::string own{gogOwnPlatform};

    const fs::path data = gogData(dir, "gog-native");
    GogInstallJob native{GogInstallJob::Options{.dataDir = data, .gogdl = gogdl.string()}};
    native.setBuilds(everyBuild, false);
    expect(native.start("native", "Native"), "a GOG install starts");
    std::vector<double> seen;
    const std::vector<InstallJob::Report> reports = drain(native);
    for (const InstallJob::Report& report : reports) {
        if (report.fraction) {
            seen.push_back(*report.fraction);
        }
    }
    expect(reports.back().finished && reports.back().failure.empty(), "it finishes installed");
    expect(seen.size() == 2 && seen[0] == 0.25 && seen[1] == 1.0,
           "progress reaches the loop as gogdl logs it");
    expect(firstLine(data / "download-args") == "download native --platform " + own + " --path " +
                                                    (data / "gog-games/native").string(),
           "a game with this OS's build downloads that build");
    expect(firstLine(data / "auth-mode") == "-rw-------", "gogdl read an owner-only token file");
    expect(!fs::exists(data / "gogdl-auth.json"), "the token file is gone afterwards");
    const auto record =
        opensu::library::gog::InstallRecords{data / "gog-installs.json"}.find("native");
    expect(record && record->platform == own &&
               record->path == data / "gog-games/native/Game Folder",
           "the install is recorded with gogdl's folder and platform");

    const fs::path placedData = gogData(dir, "gog-placed");
    const fs::path placedFolder = dir / "gog-store" / "games";
    GogInstallJob placed{GogInstallJob::Options{.dataDir = placedData, .gogdl = gogdl.string()}};
    placed.setBuilds(everyBuild, false);
    placed.setFolder(placedFolder);
    expect(placed.start("native", "Native"), "a GOG install into a folder starts");
    expect(drain(placed).back().failure.empty(), "it finishes installed");
    expect(firstLine(placedFolder.parent_path() / "download-args") ==
               "download native --platform " + own + " --path " +
                   (placedFolder / "native").string(),
           "gogdl downloads under the folder it is given");
    const auto placedRecord =
        opensu::library::gog::InstallRecords{placedData / "gog-installs.json"}.find("native");
    expect(placedRecord && placedRecord->path == placedFolder / "native/Game Folder",
           "the install is recorded where gogdl put it");

    opensu::test::GogContentServer content{"winonly"};
    content.offer("B-1", {{"Game.exe", "the program"}});
    const fs::path windowsData = gogData(dir, "gog-windows");
    GogInstallJob windows{GogInstallJob::Options{
        .dataDir = windowsData, .gogdl = gogdl.string(), .endpoints = content.endpoints()}};
    windows.setBuilds({.windows = true, .linuxNative = false}, false);
    expect(windows.start("winonly", "Win"), "a Windows-only install starts");
    if (opensu::library::windowsBuildsRun) {
        expect(drain(windows).back().failure.empty(), "it finishes installed");
        const auto windowsRecord =
            opensu::library::gog::InstallRecords{windowsData / "gog-installs.json"}.find("winonly");
        expect(windowsRecord && windowsRecord->platform == "windows" &&
                   windowsRecord->build == "B-1" &&
                   firstLine(windowsRecord->path / "Game.exe") == "the program",
               "a game without this OS's build gets the Windows build, recorded as one");
    } else {
        expect(drain(windows).back().failure == noGogBuild(),
               "where Windows builds do not run, a Windows-only game is refused");
    }
    expect(!fs::exists(windowsData / "download-args"), "gogdl is not run for a Windows build");

    const fs::path pickedData = gogData(dir, "gog-picked");
    GogInstallJob picked{GogInstallJob::Options{
        .dataDir = pickedData, .gogdl = gogdl.string(), .endpoints = content.endpoints()}};
    picked.setBuilds(everyBuild, true);
    expect(picked.start("winonly", "Native"), "an install of the picked Windows build starts");
    expect(drain(picked).back().failure.empty(), "it finishes installed");
    const auto pickedRecord =
        opensu::library::gog::InstallRecords{pickedData / "gog-installs.json"}.find("winonly");
    expect(pickedRecord && pickedRecord->platform ==
                               (opensu::library::offersBuildChoice(everyBuild) ? "windows" : own),
           "the Windows build is taken where the player can pick it, this OS's own elsewhere");

    // gogdl refreshed the token while it downloaded; opensu keeps the new one.
    const fs::path rotatedData = gogData(dir, "gog-rotated");
    GogInstallJob rotated{GogInstallJob::Options{.dataDir = rotatedData, .gogdl = gogdl.string()}};
    rotated.setBuilds(everyBuild, false);
    expect(rotated.start("rotate", "Rotate"), "a long install starts");
    expect(drain(rotated).back().failure.empty(), "it finishes installed");
    const auto kept = opensu::library::gog::TokenStore::under(rotatedData).load();
    expect(kept && kept->refreshToken == "REFRESH-9",
           "the refresh token gogdl rotated is saved in " OPENSU_DISPLAY_NAME "'s token store");

    const fs::path fullData = gogData(dir, "gog-full");
    GogInstallJob full{GogInstallJob::Options{.dataDir = fullData, .gogdl = gogdl.string()}};
    full.setBuilds(everyBuild, false);
    expect(full.start("full", "Full"), "an install on a full disk starts");
    expect(drain(full).back().failure == "Not enough disk space", "it fails with gogdl's reason");
    expect(!fs::exists(fullData / "gog-installs.json") && !fs::exists(fullData / "gogdl-auth.json"),
           "a failed install records nothing and leaves no token file");

    const fs::path noneData = gogData(dir, "gog-none");
    GogInstallJob none{GogInstallJob::Options{.dataDir = noneData, .gogdl = gogdl.string()}};
    expect(none.start("native", "Native"), "a game with no listed build starts");
    expect(drain(none).back().failure == noGogBuild(), "it fails without running gogdl");
    expect(!fs::exists(noneData / "download-args"), "gogdl was not run");

    const fs::path emptyData = dir / "gog-signed-out";
    GogInstallJob signedOut{GogInstallJob::Options{.dataDir = emptyData, .gogdl = gogdl.string()}};
    signedOut.setBuilds(everyBuild, false);
    expect(signedOut.start("native", "Native"), "a signed-out install starts");
    expect(drain(signedOut).back().failure == "GOG is not signed in", "it asks for a sign-in");

    const fs::path missingData = gogData(dir, "gog-missing");
    GogInstallJob missing{
        GogInstallJob::Options{.dataDir = missingData, .gogdl = (dir / "no-gogdl").string()}};
    missing.setBuilds(everyBuild, false);
    expect(missing.start("native", "Native"), "a missing gogdl starts");
    expect(drain(missing).back().failure == "gogdl is not installed", "a missing gogdl says so");
}

void testFumarole(const fs::path& dir) {
    const fs::path args = dir / "fumarole-args";
    const fs::path stub = writeStub(dir / "fumarole", R"(echo "$@" > ')" + args.string() + R"('
exit 0
)");
    const std::string own{opensu::library::fumaroleOwnOs.empty() ? std::string_view{"windows"}
                                                                 : opensu::library::fumaroleOwnOs};
    FumaroleInstallJob job{stub.string()};
    job.setBuilds({.windows = true, .mac = true}, false);
    expect(job.start("357300", "Snakebird"), "a fumarole install starts");
    expect(drain(job).back().failure.empty(), "it finishes installed");
    expect(firstLine(args) == "install 357300 --os " + own + " --json",
           "fumarole installs this OS's own build where it can, the Windows one elsewhere");
    job.setBuilds({.windows = true, .mac = true}, true);
    expect(job.start("357300", "Snakebird"), "an install of the picked Windows build starts");
    expect(drain(job).back().failure.empty(), "it finishes installed");
    expect(firstLine(args) == "install 357300 --os windows --json",
           "the picked Windows build is installed");
    job.setBuilds({.windows = true}, false);
    expect(job.start("357300", "Snakebird"), "a Windows-only install starts");
    expect(drain(job).back().failure.empty(), "it finishes installed");
    expect(firstLine(args) == "install 357300 --os windows --json",
           "a game with only a Windows build installs that");

    job.setInto(dir / "SteamLibrary");
    expect(job.start("357300", "Snakebird"), "an install into a chosen folder starts");
    expect(drain(job).back().failure.empty(), "it finishes installed");
    expect(firstLine(args) ==
               "install 357300 --os windows --json --into " + (dir / "SteamLibrary").string(),
           "the folder chosen for Steam's games holds the game's own");

    // A Steam install fumarole runs, with no Steam client here, updates through fumarole in its
    // own folder and build.
    opensu::steam::Client steam{
        opensu::steam::Client::Options{.home = dir / "home",
                                       .executablePath = {},
                                       .session = "fumarole-update",
                                       .steamRoots = {},
                                       .containment = opensu::launch::chooseContainment()}};
    Installs installs{steam,
                      std::string{},
                      GogInstallJob::Options{.dataDir = dir / "data"},
                      stub.string(),
                      [&dir](Source) {
                          return std::optional<fs::path>{dir};
                      },
                      [](const opensu::library::Game&) {
                          return false;
                      },
                      [](const opensu::library::Game&) {
                          return false;
                      },
                      [](const opensu::library::Game&) {
                          return false;
                      }};
    opensu::library::Game fresh;
    fresh.source = Source::Steam;
    fresh.sourceId = "357300";
    fresh.title = "Snakebird";
    fresh.fromFumarole = true;
    fresh.builds = {.windows = true};
    expect(installs.start(fresh).empty(), "a game installs through fumarole");
    for (int waited = 0; installs.running() && waited < 2500; ++waited) {
        (void)installs.take();
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    expect(firstLine(args) == "install 357300 --os windows --json --into " + dir.string(),
           "into the folder Settings names for Steam");
    // A Steam game its list does not name, a paired device's say, with no Steam client running.
    opensu::library::Game unlisted = fresh;
    unlisted.sourceId = "3620";
    unlisted.title = "Zuma's Revenge";
    unlisted.fromFumarole = false;
    expect(installs.start(unlisted).empty(), "a Steam game installs where no Steam client runs");
    for (int waited = 0; installs.running() && waited < 2500; ++waited) {
        (void)installs.take();
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    expect(firstLine(args) == "install 3620 --os windows --json --into " + dir.string(),
           "fumarole installs it");

    // No Wine here: it is fetched before the game, and the game waits for it.
    bool wine = false;
    bool fetching = false;
    bool arrived = false;
    int fetched = 0;
    Installs waits{steam,
                   std::string{},
                   GogInstallJob::Options{.dataDir = dir / "data"},
                   stub.string(),
                   [&dir](Source) {
                       return std::optional<fs::path>{dir};
                   },
                   [](const opensu::library::Game&) {
                       return false;
                   },
                   [](const opensu::library::Game&) {
                       return false;
                   },
                   [](const opensu::library::Game&) {
                       return false;
                   },
                   {},
                   Installs::Wine{.missing =
                                      [&wine](const opensu::library::Game&) {
                                          return !wine;
                                      },
                                  .fetch =
                                      [&fetching, &fetched] {
                                          fetching = true;
                                          ++fetched;
                                          return std::string{};
                                      },
                                  .fetching =
                                      [&fetching] {
                                          return fetching;
                                      },
                                  .arrived =
                                      [&arrived] {
                                          return arrived;
                                      }}};
    fs::remove(args);
    expect(waits.needsWine(unlisted), "a Windows game with no Wine here needs it");
    expect(waits.start(unlisted).empty(), "its install is taken");
    for (int i = 0; i < 3; ++i) {
        expect(!waits.take(), "nothing to tell while Wine is on its way");
    }
    expect(fetched == 1 && !waits.running() && waits.waiting().size() == 1 && !fs::exists(args),
           "Wine is fetched once, and the game not started");
    wine = true;
    fetching = false;
    for (int waited = 0; !fs::exists(args) && waited < 2500; ++waited) {
        (void)waits.take();
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    while (waits.running()) {
        (void)waits.take();
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    expect(fs::exists(args) && waits.waiting().empty(), "the game follows once Wine is here");
    wine = false;
    fs::remove(args);
    expect(waits.start(unlisted).empty(), "an install waits for Wine");
    expect(!waits.take() && fetched == 2 && !waits.running(), "Wine downloads first");
    arrived = true;
    for (int waited = 0; !fs::exists(args) && waited < 2500; ++waited) {
        (void)waits.take();
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    while (waits.running()) {
        (void)waits.take();
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    expect(fs::exists(args) && waits.waiting().empty(),
           "the game downloads while Wine is unpacked");
    arrived = false;
    fetching = false;
    expect(waits.start(unlisted).empty(), "an install waits for Wine again");
    expect(!waits.take(), "its download starts");
    fetching = false;
    const std::optional<InstallJob::Report> failed = waits.take();
    expect(failed && failed->finished && failed->failure.find("Wine") != std::string::npos &&
               fetched == 3,
           "an install whose Wine did not come fails and says so");
    opensu::library::Game behind;
    behind.source = Source::Steam;
    behind.sourceId = "357300";
    behind.title = "Snakebird";
    behind.installed = true;
    behind.updateAvailable = true;
    behind.fromFumarole = true;
    behind.windowsInstall = true;
    behind.builds = {.windows = true, .mac = true};
    behind.installFolder = dir / "steamapps" / "common" / "Snakebird";
    expect(installs.update(behind).empty(), "no Steam client is needed to update it");
    for (int waited = 0; installs.running() && waited < 2500; ++waited) {
        // The app takes each report as it comes; a job stays current until it is taken.
        (void)installs.take();
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    expect(firstLine(args) ==
               "install 357300 --os windows --json --path " + behind.installFolder.string(),
           "fumarole brings its installed Windows build up to date where it lies");

    // A Steam client's install of this OS's own build, with no Steam client running: fumarole
    // updates that build in Steam's folder.
    opensu::library::Game native = behind;
    native.fromFumarole = false;
    native.windowsInstall = false;
    native.installFolder = dir / "steamapps" / "common" / "Native";
    expect(installs.update(native).empty(), "no Steam client is needed to update a Steam install");
    for (int waited = 0; installs.running() && waited < 2500; ++waited) {
        // The app takes each report as it comes; a job stays current until it is taken.
        (void)installs.take();
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    expect(firstLine(args) == "install 357300 --os " +
                                  std::string{opensu::library::fumaroleHostOs} + " --json --path " +
                                  native.installFolder.string(),
           "fumarole brings the Steam install's own build up to date where it lies");
}

void testInstalls(const fs::path& dir) {
    const fs::path slow = writeStub(dir / "legendary-routed", "sleep 0.3\nexit 0\n");
    opensu::steam::Client steam{
        opensu::steam::Client::Options{.home = dir / "home",
                                       .executablePath = {},
                                       .session = "install-test",
                                       .steamRoots = {},
                                       .containment = opensu::launch::chooseContainment()}};
    std::vector<Source> asked;
    Installs installs{steam,
                      slow.string(),
                      GogInstallJob::Options{.dataDir = dir / "data"},
                      std::string{},
                      [&asked](Source store) -> std::optional<fs::path> {
                          asked.push_back(store);
                          return std::nullopt;
                      },
                      [](const opensu::library::Game&) {
                          return false;
                      },
                      [](const opensu::library::Game&) {
                          return false;
                      },
                      [](const opensu::library::Game&) {
                          return false;
                      }};

    opensu::library::Game epic;
    epic.source = Source::Epic;
    epic.sourceId = "Fortnite";
    epic.title = "Fortnite";
    opensu::library::Game rom = epic;
    rom.source = Source::Rom;
    expect(!installs.start(rom).empty(), "a ROM is not installed");
    expect(!installs.running(), "and nothing runs for it");
    expect(installs.start(epic).empty() && installs.running(), "an Epic game starts its installer");
    expect(asked == std::vector<Source>{Source::Epic},
           "the store's folder is asked for once, when its install starts");
    expect(installs.start(epic).empty() && installs.waiting().empty(),
           "the game being installed takes no second install");
    expect(installs.title() == "Fortnite", "the running title");
    const Clock::time_point until = Clock::now() + std::chrono::seconds{20};
    bool finished = false;
    while (!finished && Clock::now() < until) {
        const std::optional<InstallJob::Report> report = installs.take();
        finished = report && report->finished;
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    expect(finished && !installs.running(), "the report comes through the router");
    expect(installs.title() == "Fortnite", "the title outlives the install");
    const std::optional<Installs::Status> epicEnd = installs.status();
    expect(epicEnd && epicEnd->store == Source::Epic && epicEnd->job.appId == "Fortnite" &&
               epicEnd->job.phase == InstallJob::Phase::Done,
           "the last install's store and state outlive it");

    // A cancel reaches the store's job that runs.
    expect(installs.start(epic).empty(), "another Epic install starts");
    installs.cancel();
    std::optional<InstallJob::Report> cancelledEnd;
    const Clock::time_point cancelUntil = Clock::now() + std::chrono::seconds{20};
    while ((!cancelledEnd || !cancelledEnd->finished) && Clock::now() < cancelUntil) {
        if (std::optional<InstallJob::Report> report = installs.take()) {
            cancelledEnd = report;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    const std::optional<Installs::Status> afterCancel = installs.status();
    expect(cancelledEnd && cancelledEnd->cancelled && afterCancel &&
               afterCancel->job.phase == InstallJob::Phase::Cancelled &&
               afterCancel->job.serial == epicEnd->job.serial + 1,
           "the running install is cancelled through the router");
    installs.cancel();
    expect(!installs.running(), "a cancel with nothing running does nothing");

    // The listing's builds reach the GOG job: with this OS's own the install goes on to need a
    // sign-in.
    opensu::library::Game gog = epic;
    gog.source = Source::Gog;
    gog.sourceId = "1";
    for (const bool own : {false, true}) {
        gog.builds = {.windows = false, .linuxNative = own, .mac = own};
        expect(installs.start(gog).empty(), "a GOG install starts");
        std::optional<InstallJob::Report> last;
        const Clock::time_point wait = Clock::now() + std::chrono::seconds{20};
        while ((!last || !last->finished) && Clock::now() < wait) {
            if (std::optional<InstallJob::Report> report = installs.take()) {
                last = report;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds{2});
        }
        expect(last && last->failure == (own ? "GOG is not signed in" : noGogBuild()),
               "the game's builds decide whether the GOG install can go on");
    }
}

void testFolderRefusal(const fs::path& dir) {
    const fs::path stub = writeStub(dir / "legendary-refusal", "exit 0\n");
    opensu::steam::Client steam{
        opensu::steam::Client::Options{.home = dir / "home",
                                       .executablePath = {},
                                       .session = "install-refusal",
                                       .steamRoots = {},
                                       .containment = opensu::launch::chooseContainment()}};
    const fs::path good = dir / "good-games";
    fs::create_directories(good);
    std::optional<fs::path> chosen;
    Installs installs{steam,
                      stub.string(),
                      GogInstallJob::Options{.dataDir = dir / "data"},
                      std::string{},
                      [&chosen](Source) {
                          return chosen;
                      },
                      [](const opensu::library::Game&) {
                          return false;
                      },
                      [](const opensu::library::Game&) {
                          return false;
                      },
                      [](const opensu::library::Game&) {
                          return false;
                      }};
    expect(installs.folderRefusal(Source::Epic).empty(), "a store that chooses is not refused");
    chosen = good;
    expect(installs.folderRefusal(Source::Epic).empty(), "a writable folder is accepted");
    chosen = dir / "nowhere";
    expect(!installs.folderRefusal(Source::Gog).empty(),
           "a missing folder is refused with a reason");
    chosen = fs::path{"relative"};
    expect(!installs.folderRefusal(Source::Steam).empty(), "a relative folder is refused");
}

void testSupports() {
    expect(Installs::supports(Source::Steam), "Steam installs");
    expect(Installs::supports(Source::Epic), "Epic installs");
    expect(Installs::supports(Source::Gog), "GOG installs");
    expect(!Installs::supports(Source::Rom), "a ROM is not installed");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "install-job"};
    const fs::path& dir = scratch.path();
    testJobLifecycle();
    testStoppedJob();
    testCancelWhileAsking();
    testEpic(dir);
    testGog(dir);
    testFumarole(dir);
    testInstalls(dir);
    testFolderRefusal(dir);
    testSupports();
    std::printf("install_job: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
