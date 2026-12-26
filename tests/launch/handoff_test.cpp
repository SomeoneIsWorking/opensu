// The launch handoff, exercised against throwaway processes.
//
// What is pinned here, all of it observable from outside the shell: start()
// blocks while the game runs and shows the shell again only once the game is
// gone; it keeps waiting across a Steam/Legendary style hand-off, where the
// program it spawned exits at once and a different process runs the game; it
// ends when the instance does or when forceClose() is called. A Steam launch waits
// for the client to be ready, asks it to run the game and watches the game's
// process; it fails while Steam is blocked or failed, and forceClose() ends the
// game's tree but not the client.
//
// start() blocks for as long as the game runs, so every launch here runs on its
// own thread and every wait is bounded: a regression in the wait reports itself
// instead of hanging the test. No display or Gamescope is needed.
#include "launch/game_windows.hpp"
#include "launch/handoff.hpp"
#include "launch/launch_progress.hpp"
#include "launch/process_tree.hpp"
#include "launch/shared_sessions.hpp"
#include "launch/steam_gate.hpp"
#include "support/fake_steam_gate.hpp"
#include "support/no_core_dumps.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <iterator>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <csignal>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using opensu::launch::GameWindows;
using opensu::launch::Handoff;
using opensu::launch::LaunchProgress;
using opensu::launch::ProcessTree;
using opensu::launch::SteamAppActivity;
using opensu::launch::SteamGate;
using opensu::launch::SteamLaunchQuestion;
using opensu::launch::SteamLaunchReply;
using opensu::launch::SteamState;
using FakeSteam = opensu::test::FakeSteamGate;
using opensu::library::Game;
using opensu::library::Source;

// Where the fixtures' programs live; tests do not read the environment.
std::vector<fs::path> searchPath() {
    return std::vector<fs::path>{"/usr/bin", "/bin"};
}

[[noreturn]] void fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    std::exit(1);
}

void expect(bool condition, const char* what) {
    if (!condition) {
        fail(what);
    }
}

void write(const fs::path& path, const std::string& body) {
    fs::create_directories(path.parent_path());
    std::ofstream out{path, std::ios::binary};
    out << body;
    expect(static_cast<bool>(out), "a fixture file could not be written");
}

std::string read(const fs::path& path) {
    std::ifstream in{path, std::ios::binary};
    return std::string{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

/// How long something that has to happen may take on a loaded machine.
constexpr std::chrono::seconds patience{60};

/// Polls until `predicate` holds or `timeout` elapses. These bounds are
/// generous; none of them is infinite, because a broken wait has to fail rather
/// than hang.
bool waitUntil(const std::function<bool()>& predicate, std::chrono::milliseconds timeout) {
    const Clock::time_point until = Clock::now() + timeout;
    while (Clock::now() < until) {
        if (predicate()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{25});
    }
    return predicate();
}

/// A display whose windows the test opens: none until show().
class FakeWindows final : public GameWindows {
  public:
    void show() {
        shown_.store(true);
    }

    bool anyOwnedBy(const std::vector<pid_t>& pids) override {
        {
            const std::lock_guard lock{mutex_};
            asked_ = pids;
        }
        return shown_.load();
    }

    std::vector<pid_t> asked() {
        const std::lock_guard lock{mutex_};
        return asked_;
    }

  private:
    std::atomic<bool> shown_{false};
    std::mutex mutex_;
    std::vector<pid_t> asked_;
};

/// One temp directory per run, holding the scripts, the pid files and the
/// markers those scripts carry. The pid keeps two concurrent runs of this test
/// from sharing a directory.
struct Fixture {
    fs::path base;
    fs::path home;

    Fixture() {
        base = fs::path{OPENSU_TEST_SCRATCH} / ("opensu-handoff-test-" + std::to_string(getpid()));
        fs::remove_all(base);
        home = base / "home";
        fs::create_directories(home);
    }

    ~Fixture() {
        fs::remove_all(base);
    }

    /// Writes a script and returns its path. Scripts are run as
    /// `/bin/sh <path>`, so they need no mode bits.
    fs::path script(const std::string& name, const std::string& body) const {
        const fs::path path = base / name;
        write(path, body);
        return path;
    }

    /// Names this run's scopes, so two runs never share one.
    std::string session() const {
        return "opensu-test-" + std::to_string(getpid());
    }

    /// A hint no process holds by accident: this run's own pid keeps a second
    /// test binary from matching the first one's marker.
    std::string marker(const std::string& stem) const {
        return "opensu-handoff-" + stem + "-" + std::to_string(getpid());
    }
};

/// The fields of /proc/<pid>/stat this test needs. `comm` (field 2) can hold
/// spaces and parentheses of its own, so parsing starts after its closing
/// parenthesis: what follows is state, ppid, pgrp, session, ...
struct Stat {
    char state{'?'};
    long ppid{0};
    long pgrp{0};
    long session{0};
};

bool readStat(pid_t pid, Stat& out) {
    const std::string text = read("/proc/" + std::to_string(pid) + "/stat");
    const std::size_t close = text.rfind(')');
    if (close == std::string::npos) {
        return false;
    }
    std::istringstream fields{text.substr(close + 1)};
    std::string state;
    if (!(fields >> state >> out.ppid >> out.pgrp >> out.session)) {
        return false;
    }
    out.state = state.empty() ? '?' : state.front();
    return true;
}

/// True while `pid` is still executing. A reaped process and a zombie both count
/// as exited: what the hand-off has to get right is that the process it spawned
/// stopped running while the game carried on.
bool running(pid_t pid) {
    Stat stat;
    return readStat(pid, stat) && stat.state != 'Z' && stat.state != 'X';
}

/// Waits for `pid` to stop running, and says whether it did so inside `window`.
bool stoppedWithin(pid_t pid, std::chrono::milliseconds window) {
    return waitUntil(
        [pid] {
            return !running(pid);
        },
        window);
}

/// The pid a launched program recorded for itself, or 0 while it has not written
/// a complete one yet.
pid_t recordedPid(const fs::path& pidFile) {
    const std::string text = read(pidFile);
    if (text.empty()) {
        return 0;
    }
    try {
        return static_cast<pid_t>(std::stol(text));
    } catch (const std::exception&) {
        return 0;
    }
}

/// Waits for a launched program to write down its own pid, failing with `what`
/// when it never does.
pid_t awaitRecordedPid(const fs::path& pidFile, const char* what) {
    expect(waitUntil(
               [&pidFile] {
                   return recordedPid(pidFile) > 0;
               },
               patience),
           what);
    return recordedPid(pidFile);
}

/// hide and show are called from the thread running start(), so the order they
/// happened in is recorded in a counter instead of being assumed.
struct Shell {
    std::atomic<int> hidden{0};
    std::atomic<int> shown{0};
    std::atomic<int> calls{0};
    std::atomic<int> hiddenAt{0};
    std::atomic<int> shownAt{0};
    std::atomic<bool> returned{false};
    /// How many times `ended` was called, and the last status it had.
    std::atomic<int> endings{0};
    std::atomic<int> endedWith{-2};
    /// How many times Steam's question was asked, and the player's answer once `answered`.
    std::atomic<int> asks{0};
    std::atomic<bool> answered{false};
    std::atomic<bool> accepts{false};
    std::mutex progressMutex;
    std::vector<LaunchProgress> progress;

    void hide() {
        hiddenAt.store(calls.fetch_add(1));
        hidden.fetch_add(1);
    }

    void show() {
        shownAt.store(calls.fetch_add(1));
        shown.fetch_add(1);
    }

    void report(const LaunchProgress& now) {
        const std::lock_guard lock{progressMutex};
        progress.push_back(now);
    }

    std::optional<LaunchProgress> latestProgress() {
        const std::lock_guard lock{progressMutex};
        if (progress.empty()) {
            return std::nullopt;
        }
        return progress.back();
    }

    /// True when start() returned inside `window`. The tests use the inverse: to
    /// prove it is still waiting.
    bool returnedWithin(std::chrono::milliseconds window) const {
        return waitUntil(
            [this] {
                return returned.load();
            },
            window);
    }
};

Game makeGame(const std::string& id, const std::string& program, std::vector<std::string> args,
              std::string hint) {
    Game game;
    game.id = id;
    game.source = Source::Epic;
    game.title = id;
    game.installed = true;
    game.processHint = std::move(hint);
    game.launch.program = program;
    game.launch.args = std::move(args);
    return game;
}

struct Outcome {
    bool ok{false};
    std::string failure;
};

/// start() is documented to block, so every launch goes on its own thread.
std::future<Outcome> startOnWorker(Handoff& handoff, Handoff::Run& run, const Game& game,
                                   Shell& shell, std::vector<std::string> environment = {},
                                   std::function<bool()> shown = {},
                                   std::function<bool()> pictured = {}) {
    return std::async(std::launch::async, [&handoff, &run, &game, &shell,
                                           environment = std::move(environment),
                                           shown = std::move(shown),
                                           pictured = std::move(pictured)]() {
        Outcome outcome;
        const Handoff::Hooks hooks{
            .hide =
                [&shell] {
                    shell.hide();
                },
            .show =
                [&shell] {
                    shell.show();
                },
            .progress =
                [&shell](const LaunchProgress& now) {
                    shell.report(now);
                },
            .question =
                [&shell](const SteamLaunchQuestion& question) -> std::optional<SteamLaunchReply> {
                ++shell.asks;
                if (!shell.answered) {
                    return std::nullopt;
                }
                return shell.accepts ? SteamLaunchReply{question.answers.back().value}
                                     : SteamLaunchReply{};
            },
            .ended =
                [&shell](int status) {
                    shell.endedWith.store(status);
                    shell.endings.fetch_add(1);
                },
            .shown = shown,
            .pictured = pictured,
            .blank =
                [&shell](bool blank) {
                    blank ? shell.show() : shell.hide();
                }};
        outcome.ok = handoff.start(run, game, hooks, environment, outcome.failure);
        shell.returned.store(true);
        return outcome;
    });
}

/// Waits for start() to return, reporting instead of blocking forever.
Outcome awaitStart(std::future<Outcome>& pending, const char* what,
                   std::chrono::seconds bound = std::chrono::seconds{60}) {
    if (pending.wait_for(bound) != std::future_status::ready) {
        std::fprintf(stderr, "FAIL: %s: start() did not return within %llds\n", what,
                     (long long)bound.count());
        std::exit(1);
    }
    return pending.get();
}

std::chrono::milliseconds since(Clock::time_point began) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - began);
}

/// A game process that records its own pid and then runs for `seconds`. Its
/// script is named after the marker, so the running process's command line
/// carries the hint -- which is what a real source's hint is, a substring of the
/// game's own command line.
struct RunningGame {
    fs::path pidFile;
    Game game;
};

RunningGame runningGame(const Fixture& fixture, const std::string& stem, int seconds,
                        int status = 0) {
    const std::string marker = fixture.marker(stem);
    const fs::path pidFile = fixture.base / (stem + ".pid");
    const std::string body = "#!/bin/sh\n"
                             "echo $$ > \"" +
                             pidFile.string() +
                             "\"\n"
                             "sleep " +
                             std::to_string(seconds) + "\nexit " + std::to_string(status) + "\n";
    const fs::path script = fixture.script(marker + ".sh", body);
    return RunningGame{pidFile, makeGame(stem, "/bin/sh", {script.string()}, marker)};
}

/// start() hides the shell, stays inside its wait for as long as the game runs,
/// and shows the shell again once the game is over.
void testStartBlocksUntilTheGameIsOver() {
    const Fixture fixture;
    const RunningGame child = runningGame(fixture, "blocking", 4);
    Shell shell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};

    const Clock::time_point began = Clock::now();
    std::future<Outcome> pending = startOnWorker(handoff, run, child.game, shell);

    const pid_t pid =
        awaitRecordedPid(child.pidFile, "the launched program was started and recorded its pid");
    expect(running(pid), "the launched program is running");

    // Two seconds of a four second game: the wait must not end inside that
    // window, or the shell would come back while the game is still running.
    expect(!shell.returnedWithin(std::chrono::seconds{2}),
           "start() returned while the game was still running");
    expect(running(pid), "the game was still running for that whole window");
    expect(shell.hidden.load() == 1, "the shell was hidden once while the game runs");
    expect(shell.shown.load() == 0, "the shell is not shown again while the game runs");

    const Outcome outcome = awaitStart(pending, "start() returns when the game exits");
    const std::chrono::milliseconds elapsed = since(began);
    expect(outcome.ok, "a game that ran to completion reports success");
    expect(outcome.failure.empty(), "a game that ran to completion reports no failure");
    expect(elapsed >= std::chrono::seconds{4}, "start() stayed blocked for the whole game");
    expect(elapsed < std::chrono::seconds{30}, "start() returned promptly after the game ended");
    expect(!running(pid), "the game process is gone by the time start() returns");
    expect(shell.shown.load() == 1, "the shell was shown again, once");
    expect(shell.hiddenAt.load() < shell.shownAt.load(), "hide precedes show");
}

/// A Steam game fumarole installed runs as openSU's own process, Steam ready or not.
void testFumaroleGameRunsWithoutSteam() {
    const Fixture fixture;
    RunningGame child = runningGame(fixture, "fumarole", 2);
    child.game.source = Source::Steam;
    child.game.fromFumarole = true;
    Shell shell;
    FakeSteam steam{SteamState::Initializing};
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending = startOnWorker(handoff, run, child.game, shell);
    const pid_t pid = awaitRecordedPid(child.pidFile, "fumarole's launch started at once");
    expect(running(pid), "the game is running while Steam still initializes");
    const Outcome outcome = awaitStart(pending, "start() returns when the game exits");
    expect(outcome.ok && outcome.failure.empty(), "a fumarole game that ran reports success");
    expect(!running(pid), "the game is gone when start() returns");
}

/// What the caller adds to the environment is in the game's.
void testEnvironmentReachesTheGame() {
    const Fixture fixture;
    const std::string marker = fixture.marker("environment");
    const fs::path seen = fixture.base / "environment.txt";
    const fs::path script = fixture.script(marker + ".sh", "#!/bin/sh\n"
                                                           "echo \"$OPENSU_TEST_VALUE\" > \"" +
                                                               seen.string() +
                                                               "\"\n"
                                                               "sleep 1\n");
    const Game entry = makeGame("environment", "/bin/sh", {script.string()}, marker);
    Shell shell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending =
        startOnWorker(handoff, run, entry, shell, {"OPENSU_TEST_VALUE=from-the-shell"});
    const Outcome outcome = awaitStart(pending, "start() returns when the game exits");
    expect(outcome.ok, "the game ran");
    std::ifstream in{seen};
    std::string value;
    std::getline(in, value);
    expect(value == "from-the-shell", "the game saw the variable it was given");
}

/// How a game in a ProcessLauncher ended reaches the caller: a crash as 128 plus its signal, a
/// clean exit as 0, and a game closed through forceClose() not at all.
void testExitStatusIsReported() {
    const Fixture fixture;
    const auto launchScript = [&fixture](const std::string& stem, const std::string& body) {
        const std::string marker = fixture.marker(stem);
        const fs::path script = fixture.script(marker + ".sh", "#!/bin/sh\n" + body);
        return makeGame(stem, "/bin/sh", {script.string()}, marker);
    };
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    const Game crashing = launchScript("segv", "sleep 1\nkill -SEGV $$\n");
    Shell crashed;
    std::future<Outcome> pending = startOnWorker(handoff, run, crashing, crashed);
    expect(awaitStart(pending, "a crashing game ends").ok, "a crash is not a launch failure");
    expect(crashed.endings.load() == 1 && crashed.endedWith.load() == 128 + SIGSEGV,
           "a crash is reported as 128 plus SIGSEGV");

    const Game clean = launchScript("clean", "sleep 1\nexit 0\n");
    Shell exited;
    pending = startOnWorker(handoff, run, clean, exited);
    expect(awaitStart(pending, "a clean game ends").ok, "a clean exit is a success");
    expect(exited.endings.load() == 1 && exited.endedWith.load() == 0, "a clean exit is 0");

    const RunningGame closed = runningGame(fixture, "closed-by-player", 600);
    Shell forced;
    pending = startOnWorker(handoff, run, closed.game, forced);
    awaitRecordedPid(closed.pidFile, "the game to be closed started");
    run.forceClose();
    expect(awaitStart(pending, "a closed game ends").ok, "a forced close is not a failure");
    expect(forced.endings.load() == 0, "a game the player closed reports no ending");
}

/// The Steam/Legendary shape: the program that was spawned exits at once, and a
/// different process starts the game a few seconds later. The child exiting says
/// nothing about the game, so start() has to keep waiting after the child is
/// gone -- both until the game appears and until it leaves.
void testStartWaitsAcrossAHandOff() {
    const Fixture fixture;
    const std::string marker = fixture.marker("handoff");
    const int gameDelaySeconds = 3;
    const int gameSeconds = 5;

    const fs::path launcherPid = fixture.base / "launcher.pid";
    const fs::path grandchildPid = fixture.base / "grandchild.pid";

    // The marker rides in the grandchild's script path, never in the launched
    // program's own command line, so a match can only ever come from the
    // process that is actually running the game.
    const fs::path game = fixture.script("grandchild-" + marker + ".sh",
                                         // `wait` keeps this shell in place: a shell that execs
                                         // its last command would replace the very command line
                                         // the marker is found in.
                                         "#!/bin/sh\n"
                                         "echo $$ > \"" +
                                             grandchildPid.string() +
                                             "\"\n"
                                             "sleep \"$1\" &\n"
                                             "wait\n");
    const fs::path launcher =
        fixture.script("launcher.sh", "#!/bin/sh\n"
                                      "echo $$ > \"" +
                                          launcherPid.string() +
                                          "\"\n"
                                          "( sleep " +
                                          std::to_string(gameDelaySeconds) + "; setsid /bin/sh \"" +
                                          game.string() + "\" " + std::to_string(gameSeconds) +
                                          " ) &\n"
                                          "exit 0\n");

    const Game entry = makeGame("handoff", "/bin/sh", {launcher.string()}, marker);
    expect(!ProcessTree::anyMatches(marker), "the marker matches nothing before the launch");

    Shell shell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    const Clock::time_point began = Clock::now();
    std::future<Outcome> pending = startOnWorker(handoff, run, entry, shell);

    const pid_t launcherChild =
        awaitRecordedPid(launcherPid, "the launched program was started and recorded its pid");
    expect(stoppedWithin(launcherChild, patience),
           "the launched program exited while the game had not even started");

    // The launched program is gone and nothing matches the hint: start() must
    // still be waiting, and the shell must still be hidden.
    expect(!shell.returnedWithin(std::chrono::milliseconds{1500}),
           "start() returned although nothing was running yet");
    expect(shell.hidden.load() == 0, "the shell stays up until the game appears");

    const pid_t gamePid = awaitRecordedPid(grandchildPid, "the game the launcher handed off to "
                                                          "started");
    expect(waitUntil(
               [gamePid] {
                   return running(gamePid);
               },
               patience),
           "the hand-off game is still running half a second after it appeared");
    expect(waitUntil(
               [&shell] {
                   return shell.hidden.load() == 1;
               },
               patience),
           "the shell was hidden once the game appeared");

    Stat inTable;
    expect(readStat(gamePid, inTable), "the hand-off game has a readable /proc entry");
    expect(inTable.ppid != getpid(), "the running game is not this test's own child");
    expect(ProcessTree::anyMatches(marker), "the running game's command line holds the hint");
    expect(!shell.returnedWithin(std::chrono::milliseconds{500}),
           "start() returned while the hand-off game was running");
    expect(shell.shown.load() == 0, "the shell is still hidden while the game runs");

    const Outcome outcome = awaitStart(pending, "start() returns after the hand-off game exits");
    const std::chrono::milliseconds elapsed = since(began);

    expect(outcome.ok, "a hand-off that ran to completion reports success");
    expect(outcome.failure.empty(), "a hand-off that ran to completion reports no failure");
    // The launched program exited in milliseconds; only a wait that covers the
    // process table lasts as long as the game did.
    expect(elapsed >=
               std::chrono::seconds{gameDelaySeconds + gameSeconds} - std::chrono::seconds{1},
           "start() kept waiting across the whole hand-off");
    expect(elapsed < std::chrono::seconds{60},
           "start() returned instead of waiting out its twelve hour bound");
    expect(!ProcessTree::anyMatches(marker),
           "no process holds the hint by the time start() returns");
    expect(!running(gamePid), "the hand-off game is gone by the time start() returns");
    expect(shell.shown.load() == 1, "the shell was shown again, once");
    expect(shell.hiddenAt.load() < shell.shownAt.load(), "hide precedes show");
}

/// A running game keeps the shell up, loading, until it shows a window; the display is asked
/// about the game's own processes.
void testShellWaitsForTheWindow() {
    const Fixture fixture;
    const RunningGame child = runningGame(fixture, "windowed", 600);
    Shell shell;
    FakeSteam steam;
    FakeWindows windows;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    &windows,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending = startOnWorker(handoff, run, child.game, shell);

    const pid_t pid = awaitRecordedPid(child.pidFile, "the game started");
    expect(!shell.returnedWithin(std::chrono::milliseconds{1500}), "start() waits");
    expect(shell.hidden.load() == 0, "the shell stays up while the game has no window");
    const std::optional<LaunchProgress> reported = shell.latestProgress();
    expect(reported && reported->stage == LaunchProgress::Stage::Loading,
           "a running game without a window is loading");
    const std::vector<pid_t> asked = windows.asked();
    expect(std::ranges::find(asked, pid) != asked.end(),
           "the display is asked about the game's process");

    windows.show();
    expect(waitUntil(
               [&shell] {
                   return shell.hidden.load() == 1;
               },
               patience),
           "the shell hides once the game shows a window");
    run.forceClose();
    const Outcome outcome = awaitStart(pending, "start() returns after forceClose()");
    expect(outcome.ok, "a forced close is not a failure");
    expect(shell.shown.load() == 1, "the shell was shown again, once");
}

/// A shortcut's `sh -c` that execs the game: the window's owner no longer matches the hint, and
/// the launch's own group still names it.
void testWrappedGameIsAskedAboutByItsGroup() {
    const Fixture fixture;
    const fs::path pidFile = fixture.base / "wrapped.pid";
    const Game game = makeGame("wrapped", "/bin/sh",
                               {"-c", "echo $$ > '" + pidFile.string() + "'; exec sleep 600"},
                               fixture.marker("wrapped"));
    Shell shell;
    FakeSteam steam;
    FakeWindows windows;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    &windows,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending = startOnWorker(handoff, run, game, shell);

    const pid_t pid = awaitRecordedPid(pidFile, "the wrapper started");
    expect(waitUntil(
               [pid] {
                   return read("/proc/" + std::to_string(pid) + "/cmdline").starts_with("sleep");
               },
               patience),
           "the wrapper exec'd into the game");
    expect(waitUntil(
               [&windows, pid] {
                   const std::vector<pid_t> asked = windows.asked();
                   return std::ranges::find(asked, pid) != asked.end();
               },
               patience),
           "the display is asked about the process the wrapper became");

    windows.show();
    expect(waitUntil(
               [&shell] {
                   return shell.hidden.load() == 1;
               },
               patience),
           "the wrapped game's window ends the wait");
    run.forceClose();
    const Outcome outcome = awaitStart(pending, "start() returns after forceClose()");
    expect(outcome.ok, "a forced close is not a failure");
}

/// A shortcut whose shell runs a build before the game: the build's server stays in the group
/// after the game quits, and a process elsewhere has the game's name on its command line.
void testWhatAGameLeavesBehindDoesNotHoldIt() {
    const Fixture fixture;
    const std::string marker = fixture.marker("leaves");
    const fs::path serverPid = fixture.base / "server.pid";
    const fs::path game = fixture.script(marker + ".sh", "#!/bin/sh\nsleep 1\nexit 0\n");
    const Game entry = makeGame("leaves", "/bin/sh",
                                {"-c", "setsid sleep 60 & echo $! > '" + serverPid.string() +
                                           "'; exec /bin/sh '" + game.string() + "'"},
                                marker);
    const pid_t elsewhere = fork();
    if (elsewhere == 0) {
        execl("/bin/sleep", marker.c_str(), "60", nullptr);
        _exit(127);
    }
    Shell shell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending = startOnWorker(handoff, run, entry, shell);
    const pid_t server = awaitRecordedPid(serverPid, "the build's server started");
    const Outcome outcome = awaitStart(pending, "start() returns when the game quits by itself",
                                       std::chrono::seconds{20});
    expect(outcome.ok, "a game that quit by itself reports success");
    expect(shell.endings.load() == 1 && shell.endedWith.load() == 0, "with its own status");
    expect(shell.shown.load() == 1, "the shell was shown again");
    expect(stoppedWithin(server, patience), "what it left in its group is ended with it");
    expect(ProcessTree::anyMatches(marker), "a process elsewhere has the game's name all along");
    kill(elsewhere, SIGKILL);
    waitpid(elsewhere, nullptr, 0);
}

/// A launcher that ends once its game shows: the game carries no hint, and its window holds it.
void testAWindowInTheGroupHoldsTheGame() {
    const Fixture fixture;
    const fs::path pidFile = fixture.base / "handed.pid";
    const Game entry =
        makeGame("handed", "/bin/sh",
                 {"-c", "setsid sleep 600 & echo $! > '" + pidFile.string() + "'; sleep 1"},
                 fixture.marker("handed"));
    Shell shell;
    FakeSteam steam;
    FakeWindows windows;
    windows.show();
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    &windows,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending = startOnWorker(handoff, run, entry, shell);
    const pid_t game = awaitRecordedPid(pidFile, "the launcher started its game");
    expect(!shell.returnedWithin(std::chrono::seconds{3}),
           "start() waits while a process of the group has a window");
    expect(running(game), "and the game goes on");
    run.forceClose();
    expect(awaitStart(pending, "start() returns after forceClose()").ok, "a close is no failure");
}

/// A game in the shell's own window has none for the display to find: its first frame ends the
/// wait.
void testFirstFrameEndsTheCard() {
    const Fixture fixture;
    const RunningGame child = runningGame(fixture, "hosted", 600);
    Shell shell;
    FakeSteam steam;
    FakeWindows windows;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    &windows,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::atomic<bool> drawn{false};
    std::future<Outcome> pending = startOnWorker(handoff, run, child.game, shell, {}, [&drawn] {
        return drawn.load();
    });

    const pid_t pid = awaitRecordedPid(child.pidFile, "the game started");
    expect(!shell.returnedWithin(std::chrono::milliseconds{500}), "start() waits");
    expect(shell.hidden.load() == 0, "the card stays until a frame is on screen");
    expect(waitUntil(
               [&shell] {
                   const std::optional<LaunchProgress> reported = shell.latestProgress();
                   return reported && reported->stage == LaunchProgress::Stage::Starting;
               },
               patience),
           "the card goes on saying it is starting");
    const std::vector<pid_t> asked = windows.asked();
    expect(std::ranges::find(asked, pid) == asked.end(), "the display is not asked");

    drawn.store(true);
    expect(waitUntil(
               [&shell] {
                   return shell.hidden.load() == 1;
               },
               std::chrono::seconds{1}),
           "the first frame hands over at once");
    run.forceClose();
    const Outcome outcome = awaitStart(pending, "start() returns after forceClose()");
    expect(outcome.ok, "a forced close is not a failure");
}

/// A game that leaves before it ever shows a window is reported, and never hid the shell.
void testPictureGoneBringsTheCardBack() {
    const Fixture fixture;
    const RunningGame child = runningGame(fixture, "between", 60);
    Shell shell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::atomic<bool> picture{true};
    const auto pictured = [&picture] {
        return picture.load();
    };
    std::future<Outcome> pending =
        startOnWorker(handoff, run, child.game, shell, {}, pictured, pictured);
    const auto hidden = [&shell](bool wanted) {
        return waitUntil(
            [&shell, wanted] {
                return (shell.hidden.load() > shell.shown.load()) == wanted;
            },
            std::chrono::seconds{10});
    };
    expect(hidden(true), "the shell goes at the game's first picture");
    picture.store(false);
    expect(hidden(false), "the shell is back while the running game shows no picture");
    expect(!shell.returned.load(), "the game is still waited for");
    picture.store(true);
    expect(hidden(true), "the shell goes again at the next picture");
    picture.store(false);
    expect(hidden(false), "the shell is back once more");
    run.forceClose();
    expect(awaitStart(pending, "closing a game without a picture").ok, "it closes cleanly");
    expect(shell.shown.load() >= shell.hidden.load(), "the shell stays");
}

void testQuietGameTellsItsLog() {
    using opensu::launch::awaitedPicture;
    using opensu::launch::quietAfter;
    const Fixture fixture;
    const fs::path log = fixture.base / "game.log";
    std::ofstream{log} << "first\nThe game cannot find its files\n\n";
    const auto before = LaunchProgress::Stage::Starting;
    expect(awaitedPicture(quietAfter - std::chrono::seconds{1}, log, before).stage == before,
           "a game gets its time for the first picture");
    const LaunchProgress quiet = awaitedPicture(quietAfter, log, before);
    expect(quiet.stage == LaunchProgress::Stage::Quiet &&
               quiet.task == "The game cannot find its files",
           "then the player reads the last its log says");
    expect(awaitedPicture(quietAfter, fixture.base / "none", before).task.empty(),
           "a game without a log says nothing");
}

void testGameLeavingBeforeAWindowFails() {
    const Fixture fixture;
    const RunningGame child = runningGame(fixture, "windowless", 2);
    Shell shell;
    FakeSteam steam;
    FakeWindows windows;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    &windows,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending = startOnWorker(handoff, run, child.game, shell);
    const Outcome outcome =
        awaitStart(pending, "start() returns when the game leaves", std::chrono::seconds{20});
    expect(!outcome.ok, "a game that never showed a window fails");
    expect(outcome.failure == child.game.title + " closed before it showed a window",
           "the failure says so");
    expect(shell.hidden.load() == 0 && shell.shown.load() == 0, "the shell was never hidden");
}

/// A program that fails before the window, gogdl that cannot import itself, says with what status.
void testFailingProgramNamesItsStatus() {
    const Fixture fixture;
    const RunningGame child = runningGame(fixture, "failing", 2, 3);
    Shell shell;
    FakeSteam steam;
    FakeWindows windows;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    &windows,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending = startOnWorker(handoff, run, child.game, shell);
    const Outcome outcome =
        awaitStart(pending, "start() returns when the program fails", std::chrono::seconds{20});
    expect(outcome.failure ==
               child.game.title +
                   " closed before it showed a window (its program ended with status 3)",
           "the failure names the status");
}

/// Two games of one place share its session: it starts before the first, outside either game's
/// group, so closing one game leaves it and the other running; the last one out stops it.
void testSharedSessionOutlivesOneGame() {
    const Fixture fixture;
    const std::string sharedMarker = fixture.marker("shared-server");
    const fs::path server = fixture.script(sharedMarker + ".sh", "#!/bin/sh\nsleep 60\n");
    const fs::path stopped = fixture.base / "stopped";
    const opensu::library::SharedSession session{
        .key = "prefix",
        .start = {"/bin/sh", "-c", R"(setsid /bin/sh "$0" >/dev/null 2>&1 &)", server.string()},
        .stop = {"/bin/sh", "-c", R"(: > "$0")", stopped.string()},
        .environment = {}};
    RunningGame first = runningGame(fixture, "shared-first", 60);
    RunningGame second = runningGame(fixture, "shared-second", 60);
    first.game.launch.shared = session;
    second.game.launch.shared = session;
    Shell firstShell;
    Shell secondShell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run firstRun{handoff};
    Handoff::Run secondRun{handoff};
    std::future<Outcome> firstPending = startOnWorker(handoff, firstRun, first.game, firstShell);
    const pid_t firstPid = awaitRecordedPid(first.pidFile, "the first game started");
    expect(ProcessTree::anyMatches(sharedMarker), "the shared session runs before the game");
    std::future<Outcome> secondPending =
        startOnWorker(handoff, secondRun, second.game, secondShell);
    const pid_t secondPid = awaitRecordedPid(second.pidFile, "the second game started");

    firstRun.forceClose();
    awaitStart(firstPending, "the first game closes");
    expect(!running(firstPid), "the closed game is gone");
    expect(running(secondPid), "the other game goes on");
    expect(ProcessTree::anyMatches(sharedMarker) && !fs::exists(stopped),
           "and so does what they share");

    secondRun.forceClose();
    awaitStart(secondPending, "the second game closes");
    expect(fs::exists(stopped), "the last game out stops the session");
    expect(waitUntil(
               [&] {
                   return !ProcessTree::anyMatches(sharedMarker);
               },
               patience),
           "and its group ends with it");
}

/// A place is readied once, before its first session's start; one it fails starts nothing, and a
/// game that would ready it otherwise is kept out while it is in use.
void testAPlaceIsReadiedBeforeItsSession() {
    const Fixture fixture;
    opensu::launch::SharedSessions sessions{
        fixture.session(), opensu::launch::chooseContainment(), fixture.base / "ready", {}};
    const fs::path place = fixture.base / "place";
    opensu::library::SharedSession readied{
        .key = place.string(),
        .start = {"/bin/sh", "-c", R"(test -d "$0")", place.string()},
        .stop = {},
        .environment = {},
        .ready = [](const std::string& key, std::string& failure) {
            failure = "readied before";
            return fs::create_directory(key);
        }};
    std::string failure;
    expect(sessions.join(readied, failure), "the place is readied before the start needs it");
    expect(sessions.join(readied, failure), "and only by the first game there");
    opensu::library::SharedSession other = readied;
    other.ready = nullptr;
    expect(!sessions.join(other, failure) && failure.find("another runner") != std::string::npos,
           "a game of another runner is kept out");
    sessions.leave(readied);
    sessions.leave(readied);
    expect(!sessions.join(readied, failure) && failure == "readied before",
           "a place that cannot be readied starts nothing");
}

void testAPlaceIsSetUpOnceWithNothingRunning() {
    const Fixture fixture;
    opensu::launch::SharedSessions sessions{
        fixture.session(), opensu::launch::chooseContainment(), fixture.base / "once", {}};
    const fs::path mark = fixture.base / "mark";
    const opensu::library::SharedSession plain{.key = fixture.base.string(),
                                               .start = {"/bin/sh", "-c", ":"},
                                               .stop = {},
                                               .environment = {}};
    opensu::library::SharedSession fixed = plain;
    fixed.start.back() = R"(test -e ")" + mark.string() + R"(")";
    fixed.once = {"/bin/sh", "-c", R"(: >"$0"; exit 1)", mark.string()};
    std::string failure;
    expect(sessions.join(plain, failure), "a game holds the place");
    expect(!sessions.join(fixed, failure) && !fs::exists(mark) &&
               failure.find("close") != std::string::npos,
           "one that must set it up first is refused while it runs");
    sessions.leave(plain);
    expect(sessions.join(fixed, failure) && fs::exists(mark),
           "and sets it up before its session, which starts even when that failed");
    sessions.leave(fixed);
}

/// A session whose start waits for `gate`, noting each start in `starts` and its stop in `stopped`.
opensu::library::SharedSession gatedSession(const fs::path& dir) {
    fs::create_directories(dir);
    return {.key = dir.string(),
            .start = {"/bin/sh", "-c",
                      R"(echo started >> "$0/starts"; until [ -e "$0/gate" ]; do sleep 0.05; done)",
                      dir.string()},
            .stop = {"/bin/sh", "-c", R"(: > "$0/stopped")", dir.string()},
            .environment = {}};
}

/// Two joins of one place during its start wait for that one start, and another place's session
/// comes up meanwhile; the last one out stops it.
void testJoinDuringAStartSharesIt() {
    const Fixture fixture;
    const fs::path slow = fixture.base / "slow";
    const fs::path other = fixture.base / "other";
    const opensu::library::SharedSession session = gatedSession(slow);
    const opensu::library::SharedSession quick = gatedSession(other);
    write(other / "gate", "");
    opensu::launch::SharedSessions sessions{
        fixture.session(), opensu::launch::chooseContainment(), fixture.base / "games", {}};
    const auto join = [&sessions, &session] {
        std::string failure;
        return sessions.join(session, failure);
    };
    std::future<bool> update = std::async(std::launch::async, join);
    expect(waitUntil(
               [&slow] {
                   return fs::exists(slow / "starts");
               },
               patience),
           "the session starts");
    std::future<bool> game = std::async(std::launch::async, join);
    std::string failure;
    expect(sessions.join(quick, failure), "another place's session comes up meanwhile");
    sessions.leave(quick);
    expect(update.wait_for(std::chrono::seconds{0}) == std::future_status::timeout &&
               game.wait_for(std::chrono::milliseconds{200}) == std::future_status::timeout,
           "both wait for the start");
    write(slow / "gate", "");
    expect(update.get() && game.get(), "both hold the session once it is up");
    expect(read(slow / "starts") == "started\n", "it started once");
    sessions.leave(session);
    expect(!fs::exists(slow / "stopped"), "the one left keeps it up");
    sessions.leave(session);
    expect(fs::exists(slow / "stopped"), "the last one out stops it");
}

/// A join told to stop ends the start it runs, and one waiting for that start fails with it.
void testStoppedJoinEndsItsStart() {
    const Fixture fixture;
    const fs::path slow = fixture.base / "slow";
    const opensu::library::SharedSession session = gatedSession(slow);
    opensu::launch::SharedSessions sessions{
        fixture.session(), opensu::launch::chooseContainment(), fixture.base / "games", {}};
    std::stop_source stop;
    std::future<bool> starter =
        std::async(std::launch::async, [&sessions, &session, token = stop.get_token()] {
            std::string failure;
            return sessions.join(session, failure, token);
        });
    expect(waitUntil(
               [&slow] {
                   return fs::exists(slow / "starts");
               },
               patience),
           "the session starts");
    stop.request_stop();
    expect(starter.wait_for(std::chrono::seconds{20}) == std::future_status::ready &&
               !starter.get(),
           "the join ends without the session");
    expect(fs::exists(slow / "stopped"), "what had started is stopped");
    write(slow / "gate", "");
    std::string failure;
    expect(sessions.join(session, failure), "the place can be joined again");
    sessions.leave(session);
}

/// A command that cannot be started is refused at once, naming the program,
/// before the shell is hidden.
void testMissingProgramReportsFailurePromptly() {
    const Fixture fixture;
    const std::string program = (fixture.base / "no-such-program").string();
    const Game entry = makeGame("missing", program, {"--now"}, fixture.marker("missing"));

    Shell shell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    const Clock::time_point began = Clock::now();
    std::future<Outcome> pending = startOnWorker(handoff, run, entry, shell);
    const Outcome outcome =
        awaitStart(pending, "a launch of a missing program returns", std::chrono::seconds{20});

    expect(!outcome.ok, "a program that does not exist fails");
    expect(outcome.failure == "could not start no-such-program",
           "the failure names the program that could not be started, not its folder");
    expect(since(began) < std::chrono::seconds{5}, "the failure is reported at once");
    expect(shell.hidden.load() == 0, "the shell was never hidden for a refused launch");
}

/// forceClose() during the run phase stops the instance, so start() returns and
/// shows the shell although the game had hours left.
void testForceCloseEndsTheRunPhase() {
    const Fixture fixture;
    const RunningGame child = runningGame(fixture, "forced", 600);
    Shell shell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending = startOnWorker(handoff, run, child.game, shell);

    const pid_t pid = awaitRecordedPid(child.pidFile, "the game started");
    expect(waitUntil(
               [&child] {
                   return ProcessTree::anyMatches(child.game.processHint);
               },
               patience),
           "the game is in the process table");
    expect(!shell.returnedWithin(std::chrono::milliseconds{1500}), "start() waits while it runs");

    const Clock::time_point began = Clock::now();
    run.forceClose();
    const Outcome outcome =
        awaitStart(pending, "start() returns after forceClose()", std::chrono::seconds{10});
    expect(outcome.ok && outcome.failure.empty(), "a forced close is not a failure");
    expect(since(began) < std::chrono::seconds{8}, "start() returned promptly");
    expect(shell.shown.load() == 1, "show() fired once");
    expect(stoppedWithin(pid, patience), "the game is gone");
}

/// forceClose() returns at once, from the caller's thread, although the scope's stop takes long:
/// the thread in start() does the stop.
void testForceCloseReturnsWhileTheStopIsSlow() {
    const Fixture fixture;
    const fs::path shims = fixture.base / "slow-stop";
    write(shims / "systemctl", "#!/bin/sh\ncase \" $* \" in *\" stop \"*) sleep 3 ;; esac\n"
                               "exec /usr/bin/systemctl \"$@\"\n");
    fs::permissions(shims / "systemctl", fs::perms::owner_all);
    setenv("PATH", (shims.string() + ":/usr/bin:/bin").c_str(), 1);
    const RunningGame child = runningGame(fixture, "slow-stop", 600);
    Shell shell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending = startOnWorker(handoff, run, child.game, shell);
    const pid_t pid = awaitRecordedPid(child.pidFile, "the game started");
    expect(waitUntil(
               [&shell] {
                   return shell.hidden.load() == 1;
               },
               patience),
           "the game is running");

    const Clock::time_point began = Clock::now();
    run.forceClose();
    expect(since(began) < std::chrono::milliseconds{100}, "forceClose() returns at once");
    const Outcome outcome =
        awaitStart(pending, "start() returns after forceClose()", std::chrono::seconds{15});
    expect(outcome.ok && outcome.failure.empty(), "a forced close is not a failure");
    expect(shell.shown.load() == 1, "show() fired once");
    expect(stoppedWithin(pid, patience), "the game is gone");
    setenv("PATH", "/usr/bin:/bin", 1);
}

/// forceClose() before the game ever appears also ends the wait.
void testForceCloseEndsTheStartPhase() {
    const Fixture fixture;
    const Game entry = makeGame("never", "/bin/sleep", {"600"}, fixture.marker("never"));
    Shell shell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending = startOnWorker(handoff, run, entry, shell);

    expect(!shell.returnedWithin(std::chrono::milliseconds{1500}),
           "start() waits for a game that has not appeared");
    run.forceClose();
    const Outcome outcome =
        awaitStart(pending, "start() returns after forceClose()", std::chrono::seconds{10});
    expect(outcome.ok, "a forced close is not a failure");
    expect(shell.hidden.load() == 0 && shell.shown.load() == 0,
           "a game that never appeared never hid the shell");
}

/// The instance ending without the game ever appearing ends the wait with a
/// failure instead of sitting out the appearance bound.
void testInstanceExitEndsTheWait() {
    const Fixture fixture;
    const Game entry = makeGame("quick", "/bin/sh", {"-c", "exit 3"}, fixture.marker("quick"));
    Shell shell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending = startOnWorker(handoff, run, entry, shell);
    const Outcome outcome =
        awaitStart(pending, "start() returns when the instance exits", std::chrono::seconds{20});
    expect(!outcome.ok, "a game that never appeared fails");
    expect(outcome.failure.ends_with(" did not start (its program ended with status 3)"),
           "the failure says so, with the status");
    expect(shell.hidden.load() == 0 && shell.shown.load() == 0,
           "a game that never appeared never hid the shell");
}

/// A program that ends with a status its launch knows is told in the launch's words.
void testKnownRefusalIsToldInWords() {
    const Fixture fixture;
    Game entry = makeGame("refused", "/bin/sh", {"-c", "exit 75"}, fixture.marker("refused"));
    entry.launch.refusals = {{75, "Try again later."}};
    Shell shell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    std::future<Outcome> pending = startOnWorker(handoff, run, entry, shell);
    const Outcome outcome =
        awaitStart(pending, "start() returns when the instance exits", std::chrono::seconds{20});
    expect(!outcome.ok && outcome.failure.ends_with(" did not start. Try again later."),
           "a status the launch knows is told in its words");
}

/// A `steam` that answers `-applaunch <id>` the way a running client does: it
/// starts the game under a shell whose last argument is `AppId=<id>`, outside the
/// caller's process group, and exits at once. Returns the directory it lives in.
struct FakeSteamProgram {
    fs::path bin;
    fs::path launchLog;
    fs::path gamePid;
    std::string appId;
    Game game;

    /// The game starts once `gate` exists, as a game Steam updates first starts after it.
    fs::path gate;

    /// With `setupSeconds`, Steam first runs a setup process under the app's id for that long,
    /// then leaves `gapSeconds` with nothing running, as it does for an install script.
    FakeSteamProgram(const Fixture& fixture, int gameSeconds, int setupSeconds = 0,
                     double gapSeconds = 0.0) {
        appId = std::to_string(getpid());
        bin = fixture.base / "bin";
        launchLog = fixture.base / "steam-launches.log";
        gamePid = fixture.base / "steam-game.pid";
        gate = fixture.base / "steam-gate";
        write(gate, "");
        const fs::path program = bin / "steam";
        // The waiting shell's command line has no AppId, so nothing matches before the gate opens.
        // It gives up once the test or its folder is gone, for a test that never opens the gate or
        // is killed.
        write(program, "#!/bin/sh\n"
                       "[ \"$1\" = \"-applaunch\" ] || exit 2\n"
                       "echo \"$2\" >> \"" +
                           launchLog.string() +
                           "\"\n"
                           "setsid sh -c '" +
                           setup(setupSeconds, gapSeconds) + "while [ ! -e \"" + gate.string() +
                           "\" ]; do [ -d \"" + bin.string() + "\" ] && kill -0 " + appId +
                           " 2>/dev/null || exit 0; sleep 0.1; done; exec sh -c \"echo \\$\\$ > " +
                           gamePid.string() + "; sleep " + std::to_string(gameSeconds) +
                           "; true\" \"AppId=$0\"' \"$2\" > /dev/null 2>&1 &\n"
                           "exit 0\n");
        fs::permissions(program, fs::perms::owner_all);
        game = makeGame("steam:" + appId, "steam", {"-applaunch", appId},
                        "AppId=" + appId + std::string(1, '\0'));
        game.source = Source::Steam;
    }

    static std::string setup(int seconds, double gap) {
        if (seconds == 0) {
            return {};
        }
        return "sh -c \"sleep " + std::to_string(seconds) + "\" \"AppId=$0\" Install=1; sleep " +
               std::to_string(gap) + "; ";
    }
};

/// A Steam launch holds until the client is ready, then runs through it: the shell
/// is hidden only once the game is on its way, and the client is left alone.
void testSteamWaitsForReadiness() {
    const Fixture fixture;
    const FakeSteamProgram steamProgram{fixture, 3};
    FakeSteam steam{SteamState::Initializing};
    steam.useProgram(steamProgram.bin / "steam");
    Handoff handoff{{steamProgram.bin},
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    Shell shell;
    std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);

    expect(!shell.returnedWithin(std::chrono::milliseconds{1500}),
           "a Steam launch waits while the client initializes");
    expect(shell.hidden.load() == 0, "the shell stays up while Steam initializes");
    expect(!fs::exists(steamProgram.launchLog), "nothing is launched before Steam is ready");

    steam.set(SteamState::Ready);
    const pid_t game =
        awaitRecordedPid(steamProgram.gamePid, "the game started once Steam was ready");
    expect(running(game), "the game is running");
    expect(read(steamProgram.launchLog) == steamProgram.appId + "\n",
           "steam -applaunch was run once, with the app id");
    expect(waitUntil(
               [&shell] {
                   return shell.hidden.load() == 1;
               },
               patience),
           "the shell was hidden once the game was on its way");

    const Outcome outcome = awaitStart(pending, "start() returns when the game exits");
    expect(outcome.ok && outcome.failure.empty(), "a Steam game that ran reports success");
    expect(!running(game), "the game is gone");
    expect(shell.shown.load() == 1, "the shell was shown again, once");
    expect(steam.state() == SteamState::Ready, "the client is left ready");
}

/// A desktop Steam's game is on its way once it runs: its window opens on the desktop, where
/// openSU's Gamescope cannot see it.
void testDesktopSteamGameNeedsNoSessionWindow() {
    const Fixture fixture;
    const FakeSteamProgram steamProgram{fixture, 3};
    FakeSteam steam;
    steam.useProgram(steamProgram.bin / "steam");
    steam.setInSession(false);
    FakeWindows windows;
    Handoff handoff{{steamProgram.bin},
                    fixture.session(),
                    steam,
                    &windows,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    Shell shell;
    std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);
    awaitRecordedPid(steamProgram.gamePid, "the desktop Steam started the game");
    expect(waitUntil(
               [&shell] {
                   return shell.hidden.load() == 1;
               },
               patience),
           "the shell steps aside without a window in its Gamescope");
    expect(windows.asked().empty(), OPENSU_DISPLAY_NAME "'s Gamescope is not asked about the game");
    const Outcome outcome = awaitStart(pending, "start() returns when the game exits");
    expect(outcome.ok, "the desktop Steam's game ran");
}

/// A Steam game that has to be updated first keeps the shell up, reporting the update, for as
/// long as Steam downloads it; the shell hides once the game runs.
void testSteamUpdateKeepsTheShellUp() {
    const Fixture fixture;
    const FakeSteamProgram steamProgram{fixture, 3};
    fs::remove(steamProgram.gate);
    FakeSteam steam;
    steam.useProgram(steamProgram.bin / "steam");
    steam.setUpdate(0.42);
    Handoff handoff{{steamProgram.bin},
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    Shell shell;
    std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);

    expect(waitUntil(
               [&steamProgram] {
                   return fs::exists(steamProgram.launchLog);
               },
               patience),
           "steam -applaunch was run");
    expect(!shell.returnedWithin(std::chrono::milliseconds{1500}),
           "the launch waits while Steam updates the game");
    expect(shell.hidden.load() == 0, "the shell stays up while the game is updated");
    const std::optional<LaunchProgress> reported = shell.latestProgress();
    if (!reported) {
        fail("the update's progress is reported");
    }
    expect(reported->stage == LaunchProgress::Stage::Updating && reported->fraction == 0.42,
           "the update's progress is reported");
    expect(describe(*reported) == "Updating · 42%", "and reads as such");

    steam.setUpdate(-1.0);
    write(steamProgram.gate, "");
    const pid_t game = awaitRecordedPid(steamProgram.gamePid, "the game started after its update");
    expect(waitUntil(
               [&shell] {
                   return shell.hidden.load() == 1;
               },
               patience),
           "the shell was hidden once the game ran");
    const Outcome outcome = awaitStart(pending, "start() returns when the game exits");
    expect(outcome.ok && outcome.failure.empty(), "an updated game that ran reports success");
    expect(!running(game), "the game is gone");
    expect(shell.shown.load() == 1, "the shell was shown again, once");
}

/// Steam's launch can run a setup process, then nothing, then the game: Cuphead's first launch
/// runs its install script for ten seconds and starts the game two seconds later. The launch
/// follows Steam's action across the gap and hides the shell only on the game's window.
void testSteamLaunchSpansSetupAndGap() {
    const Fixture fixture;
    const FakeSteamProgram steamProgram{fixture, 3, 1, 2.0};
    FakeSteam steam;
    steam.useProgram(steamProgram.bin / "steam");
    FakeWindows windows;
    Handoff handoff{{steamProgram.bin},
                    fixture.session(),
                    steam,
                    &windows,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    Shell shell;
    std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);
    expect(waitUntil(
               [&steamProgram] {
                   return fs::exists(steamProgram.launchLog);
               },
               patience),
           "steam -applaunch was run");
    steam.setActivity(SteamAppActivity{
        .actionId = 1, .task = "Running first-time setup", .actionEnded = false, .running = false});

    expect(!shell.returnedWithin(std::chrono::milliseconds{3500}),
           "the launch outlives the setup process and the gap after it");
    expect(shell.hidden.load() == 0, "the shell stays up without a window");
    const std::optional<LaunchProgress> reported = shell.latestProgress();
    expect(reported && reported->stage == LaunchProgress::Stage::Preparing &&
               describe(*reported) == "Running first-time setup",
           "Steam's task is the progress line");

    const pid_t game = awaitRecordedPid(steamProgram.gamePid, "the game started after the gap");
    steam.setActivity(SteamAppActivity{.actionId = 1, .actionEnded = true, .running = true});
    windows.show();
    expect(waitUntil(
               [&shell] {
                   return shell.hidden.load() == 1;
               },
               patience),
           "the shell hides on the game's window");
    expect(waitUntil(
               [game] {
                   return !running(game);
               },
               patience),
           "the game exits");
    steam.setActivity(SteamAppActivity{.actionId = 1, .actionEnded = true, .running = false});
    const Outcome outcome = awaitStart(pending, "start() returns once Steam says it is over");
    expect(outcome.ok && outcome.failure.empty(), "the launch succeeded");
    expect(shell.shown.load() == 1, "the shell was shown again, once");
}

/// An error Steam shows for the launch is the launch's failure, in Steam's words.
void testSteamLaunchErrorIsTheFailure() {
    const Fixture fixture;
    const FakeSteamProgram steamProgram{fixture, 3};
    fs::remove(steamProgram.gate);
    FakeSteam steam;
    steam.useProgram(steamProgram.bin / "steam");
    steam.setActivity(SteamAppActivity{
        .actionId = 4, .error = "Disk write failure", .actionEnded = true, .running = false});
    FakeWindows windows;
    Handoff handoff{{steamProgram.bin},
                    fixture.session(),
                    steam,
                    &windows,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    Shell shell;
    std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);
    expect(waitUntil(
               [&steamProgram] {
                   return fs::exists(steamProgram.launchLog);
               },
               patience),
           "steam -applaunch was run");
    expect(!shell.returnedWithin(std::chrono::milliseconds{1000}),
           "an error from before this launch is not this launch's");
    steam.setActivity(SteamAppActivity{
        .actionId = 5, .error = "Disk write failure", .actionEnded = true, .running = false});
    const Outcome outcome = awaitStart(pending, "start() returns on Steam's error");
    expect(!outcome.ok && outcome.failure == steamProgram.game.title + ": Disk write failure",
           "the failure is Steam's");
    expect(shell.hidden.load() == 0, "the shell was never hidden");
}

/// A game Steam already runs is returned to: no second -applaunch, which only gets Steam's
/// "Game already running" dialog.
void testSteamRunningGameIsReturnedTo() {
    const Fixture fixture;
    const FakeSteamProgram steamProgram{fixture, 3};
    FakeSteam steam;
    steam.useProgram(steamProgram.bin / "steam");
    steam.setActivity(SteamAppActivity{.actionId = 2, .actionEnded = true, .running = true});
    Handoff handoff{{steamProgram.bin},
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    Shell shell;
    std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);
    expect(waitUntil(
               [&shell] {
                   return shell.hidden.load() == 1;
               },
               patience),
           "the shell hides for the running game");
    expect(!fs::exists(steamProgram.launchLog), "Steam was not asked to launch it again");
    steam.setActivity(SteamAppActivity{.actionId = 2, .actionEnded = true, .running = false});
    const Outcome outcome = awaitStart(pending, "start() returns once the game is over");
    expect(outcome.ok, "returning to a game is a success");
    expect(shell.shown.load() == 1, "the shell was shown again, once");
}

/// Steam being blocked or failed refuses the launch by name, before anything is hidden.
void testSteamBlockedAndFailedAreRefused() {
    const Fixture fixture;
    const FakeSteamProgram steamProgram{fixture, 3};

    {
        FakeSteam steam{SteamState::Blocked};
        steam.useProgram(steamProgram.bin / "steam");
        Handoff handoff{{steamProgram.bin},
                        fixture.session(),
                        steam,
                        nullptr,
                        fixture.base / "games",
                        opensu::launch::chooseContainment(),
                        {}};
        Handoff::Run run{handoff};
        Shell shell;
        std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);
        const Outcome outcome =
            awaitStart(pending, "a blocked Steam refuses the launch", std::chrono::seconds{10});
        expect(!outcome.ok, "a launch beside a desktop Steam fails");
        expect(outcome.failure ==
                   "Steam is running on the desktop; quit it to use it inside opensu",
               "the failure is the named one");
        expect(shell.hidden.load() == 0, "the shell was never hidden");
    }
    {
        FakeSteam steam{SteamState::Failed};
        Handoff handoff{{steamProgram.bin},
                        fixture.session(),
                        steam,
                        nullptr,
                        fixture.base / "games",
                        opensu::launch::chooseContainment(),
                        {}};
        Handoff::Run run{handoff};
        Shell shell;
        std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);
        const Outcome outcome =
            awaitStart(pending, "a failed Steam refuses the launch", std::chrono::seconds{10});
        expect(!outcome.ok && outcome.failure == "Steam did not start (failed)",
               "a failed Steam is named");
        expect(shell.hidden.load() == 0, "the shell was never hidden");
    }
    expect(!fs::exists(steamProgram.launchLog), "neither refusal launched anything");
}

/// forceClose() ends the game's whole tree and returns the shell, and the Steam
/// client keeps running.
void testSteamForceCloseKillsTheGameNotTheClient() {
    const Fixture fixture;
    const FakeSteamProgram steamProgram{fixture, 600};
    FakeSteam steam;
    steam.useProgram(steamProgram.bin / "steam");
    Handoff handoff{{steamProgram.bin},
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};

    // Stands in for the client process: unrelated to the game's command line.
    const pid_t client = fork();
    expect(client >= 0, "fork");
    if (client == 0) {
        execl("/bin/sleep", "sleep", "600", static_cast<char*>(nullptr));
        std::_Exit(127);
    }

    Shell shell;
    std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);
    const pid_t game = awaitRecordedPid(steamProgram.gamePid, "the game started");
    expect(waitUntil(
               [&steamProgram] {
                   return ProcessTree::anyMatches(steamProgram.game.processHint);
               },
               patience),
           "the game is in the process table");
    expect(waitUntil(
               [game] {
                   return !ProcessTree::descendants(game).empty();
               },
               patience),
           "the game has a child process");
    const std::vector<pid_t> tree = ProcessTree::descendants(game);
    expect(!shell.returnedWithin(std::chrono::milliseconds{1500}), "start() waits while it runs");

    const Clock::time_point began = Clock::now();
    run.forceClose();
    const Outcome outcome =
        awaitStart(pending, "start() returns after forceClose()", std::chrono::seconds{10});
    expect(outcome.ok && outcome.failure.empty(), "a forced close is not a failure");
    expect(since(began) < std::chrono::seconds{8}, "start() returned promptly");
    expect(shell.shown.load() == 1, "show() fired once");
    expect(stoppedWithin(game, patience), "the game is gone");
    for (const pid_t child : tree) {
        expect(stoppedWithin(child, patience), "the game's children are gone");
    }
    expect(running(client), "the client's process was left alone");
    expect(steam.state() == SteamState::Ready, "the client is still ready");

    kill(client, SIGKILL);
    waitpid(client, nullptr, 0);
}

/// forceClose() while Steam works through the launch it accepted asks Steam to drop it, and
/// start() holds until Steam has: a game Steam starts regardless is ended, not left running unseen.
void testSteamForceCloseCancelsSteamsLaunch() {
    const Fixture fixture;
    const FakeSteamProgram steamProgram{fixture, 600};
    fs::remove(steamProgram.gate);
    FakeSteam steam;
    steam.useProgram(steamProgram.bin / "steam");
    Handoff handoff{{steamProgram.bin},
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    Shell shell;
    std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);
    expect(waitUntil(
               [&steamProgram] {
                   return fs::exists(steamProgram.launchLog);
               },
               patience),
           "steam -applaunch was run");
    steam.setActivity(SteamAppActivity{
        .actionId = 1, .task = "Synchronizing cloud", .actionEnded = false, .running = false});
    expect(!shell.returnedWithin(std::chrono::milliseconds{1000}), "the launch waits for Steam");

    run.forceClose();
    expect(waitUntil(
               [&steam] {
                   return steam.cancels() == 1;
               },
               patience),
           "Steam was asked once to drop the launch");
    expect(!shell.returnedWithin(std::chrono::milliseconds{1500}),
           "start() holds while Steam's action is unfinished");
    const std::optional<LaunchProgress> reported = shell.latestProgress();
    expect(reported && reported->stage == LaunchProgress::Stage::Cancelling,
           "the progress line says the launch is cancelling");

    write(steamProgram.gate, "");
    const pid_t game = awaitRecordedPid(steamProgram.gamePid, "Steam starts the game anyway");
    steam.setActivity(SteamAppActivity{.actionId = 1, .actionEnded = true, .running = true});
    expect(stoppedWithin(game, patience), "the game Steam started is ended");
    expect(!shell.returnedWithin(std::chrono::milliseconds{1000}),
           "start() holds while Steam says the game runs");
    steam.setActivity(SteamAppActivity{.actionId = 1, .actionEnded = true, .running = false});
    const Outcome outcome =
        awaitStart(pending, "start() returns once Steam let go", std::chrono::seconds{10});
    expect(outcome.ok && outcome.failure.empty(), "a cancelled launch is not a failure");
    expect(shell.hidden.load() == 0 && shell.shown.load() == 0, "the shell was never hidden");
    expect(steam.cancels() == 1, "one action, one cancel");
}

/// A question of Steam's launch holds it until the player answers, and the launch goes on with
/// that answer or ends as a cancelled one; a notice is passed without asking.
void testSteamLaunchAsksThePlayer() {
    for (const bool accepts : {true, false}) {
        const Fixture fixture;
        const FakeSteamProgram steamProgram{fixture, 600};
        fs::remove(steamProgram.gate);
        FakeSteam steam;
        steam.useProgram(steamProgram.bin / "steam");
        Handoff handoff{{steamProgram.bin},
                        fixture.session(),
                        steam,
                        nullptr,
                        fixture.base / "games",
                        opensu::launch::chooseContainment(),
                        {}};
        Handoff::Run run{handoff};
        Shell shell;
        std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);
        expect(waitUntil(
                   [&steamProgram] {
                       return fs::exists(steamProgram.launchLog);
                   },
                   patience),
               "steam -applaunch was run");
        using Answer = FakeSteam::Answer;
        steam.setActivity(
            SteamAppActivity{.actionId = 4, .actionEnded = false, .notice = "ShowInterstitials"});
        expect(waitUntil(
                   [&steam] {
                       return steam.answer() == Answer{4, "ShowInterstitials", "ShowInterstitials"};
                   },
                   patience) &&
                   shell.asks == 0,
               "a notice no one can see is passed, asking nothing");
        steam.setActivity(SteamAppActivity{
            .actionId = 4,
            .actionEnded = false,
            .question =
                SteamLaunchQuestion{.request = "SynchronizingCloud",
                                    .text = "?",
                                    .answers = {{"Cloud", "KeepRemote"}, {"Here", "KeepLocal"}}}});
        expect(waitUntil(
                   [&shell] {
                       return shell.asks > 0;
                   },
                   patience),
               "the player is asked");
        expect(!shell.returnedWithin(std::chrono::milliseconds{600}) &&
                   steam.answer().request == "ShowInterstitials",
               "and the launch waits, nothing answered for them");

        shell.accepts = accepts;
        shell.answered = true;
        if (accepts) {
            expect(waitUntil(
                       [&steam] {
                           return steam.answer() == Answer{4, "SynchronizingCloud", "KeepLocal"};
                       },
                       patience),
                   "answered, Steam's launch goes on with it");
            steam.setActivity(
                SteamAppActivity{.actionId = 4, .actionEnded = true, .running = true});
            expect(waitUntil(
                       [&shell] {
                           return shell.hidden.load() == 1;
                       },
                       patience),
                   "and the game shows");
        } else {
            expect(waitUntil(
                       [&steam] {
                           return steam.cancels() == 1;
                       },
                       patience),
                   "cancelled, Steam is asked to drop the launch");
        }
        steam.setActivity(SteamAppActivity{.actionId = 4, .actionEnded = true, .running = false});
        const Outcome outcome =
            awaitStart(pending, "start() returns once it is over", std::chrono::seconds{10});
        expect(outcome.ok && outcome.failure.empty(), "neither answer is a failure");
        expect(accepts || (steam.answer().request == "ShowInterstitials" && shell.hidden == 0),
               "a cancelled question is never answered and shows no game");
    }
}

/// forceClose() when Steam's launches cannot be read ends once no process of the game is left,
/// not after waiting for a record that cannot come.
void testSteamForceCloseWithUnreadLaunches() {
    const Fixture fixture;
    const FakeSteamProgram steamProgram{fixture, 600};
    fs::remove(steamProgram.gate);
    FakeSteam steam;
    steam.useProgram(steamProgram.bin / "steam");
    steam.setActivity(SteamAppActivity{.unread = true});
    Handoff handoff{{steamProgram.bin},
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    Shell shell;
    std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);
    expect(waitUntil(
               [&steamProgram] {
                   return fs::exists(steamProgram.launchLog);
               },
               patience),
           "steam -applaunch was run");
    run.forceClose();
    const Outcome outcome = awaitStart(pending, "start() returns at once with nothing to wait for",
                                       std::chrono::seconds{5});
    expect(outcome.ok && outcome.failure.empty(), "a cancelled launch is not a failure");
}

/// forceClose() while the launch waits for Steam ends the wait without starting anything.
void testSteamForceCloseCancelsTheWait() {
    const Fixture fixture;
    const FakeSteamProgram steamProgram{fixture, 3};
    FakeSteam steam{SteamState::Initializing};
    steam.useProgram(steamProgram.bin / "steam");
    Handoff handoff{{steamProgram.bin},
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    Shell shell;
    std::future<Outcome> pending = startOnWorker(handoff, run, steamProgram.game, shell);

    expect(!shell.returnedWithin(std::chrono::milliseconds{500}), "start() waits for Steam");
    run.forceClose();
    const Outcome outcome =
        awaitStart(pending, "start() returns after forceClose()", std::chrono::seconds{10});
    expect(outcome.ok && outcome.failure.empty(), "a cancelled wait is not a failure");
    expect(shell.hidden.load() == 0 && shell.shown.load() == 0, "the shell was never touched");
    expect(!fs::exists(steamProgram.launchLog), "nothing was launched");
}
/// A source that cannot identify its own process has no hint, and there is
/// nothing to watch. The handoff has to say so rather than sit out the appearance
/// bound and then report a game that is running fine as having failed to start.
void testEmptyHintIsRefusedPromptly() {
    const Fixture fixture;
    Game entry = makeGame("nohint", "/bin/sh", {"/bin/true"}, fixture.marker("nohint"));
    entry.processHint.clear();

    Shell shell;
    FakeSteam steam;
    Handoff handoff{searchPath(),
                    fixture.session(),
                    steam,
                    nullptr,
                    fixture.base / "games",
                    opensu::launch::chooseContainment(),
                    {}};
    Handoff::Run run{handoff};
    const Clock::time_point began = Clock::now();
    std::future<Outcome> pending = startOnWorker(handoff, run, entry, shell);
    const Outcome outcome =
        awaitStart(pending, "a launch with no hint is refused", std::chrono::seconds{20});
    const std::chrono::milliseconds elapsed = since(began);

    expect(!outcome.ok, "a launch with no hint fails");
    expect(outcome.failure.find("cannot tell") != std::string::npos,
           "the failure says the source cannot identify its process");
    expect(elapsed < std::chrono::seconds{5}, "the refusal is immediate");
    expect(shell.shown.load() == 0, "the shell was never hidden for a refused launch");
}

/// An empty hint must not degenerate into "every process": every launch would then
/// find a match and the shell would stay hidden for the whole watch timeout.
void testEmptyHintMatchesNothing() {
    const std::string own = read("/proc/self/cmdline");
    expect(!own.empty(), "this process has a command line");
    expect(ProcessTree::anyMatches(own), "a hint naming this process matches it");
    expect(!ProcessTree::anyMatches(""), "an empty hint matches no process at all");
}

/// A hint ending in NUL matches a whole command-line argument, never a prefix of one.
void testTerminatedHintMatchesAWholeArgument() {
    const pid_t pid = fork();
    expect(pid >= 0, "fork works");
    if (pid == 0) {
        setpgid(0, 0);
        execl("/bin/sh", "sh", "-c", "sleep 30; true", "AppId=987650", static_cast<char*>(nullptr));
        std::_Exit(127);
    }
    const std::string nul(1, '\0');
    expect(waitUntil(
               [&nul] {
                   return ProcessTree::anyMatches("AppId=987650" + nul);
               },
               patience),
           "the whole argument matches");
    expect(!ProcessTree::anyMatches("AppId=98765" + nul), "a prefix of the argument does not");
    kill(-pid, SIGKILL);
    waitpid(pid, nullptr, 0);
}

} // namespace

int main() {
    opensu::test::leaveNoCoreDumps();
    testTerminatedHintMatchesAWholeArgument();
    testStartBlocksUntilTheGameIsOver();
    testFumaroleGameRunsWithoutSteam();
    testStartWaitsAcrossAHandOff();
    testEmptyHintMatchesNothing();
    testMissingProgramReportsFailurePromptly();
    testForceCloseEndsTheRunPhase();
    testForceCloseEndsTheStartPhase();
    testForceCloseReturnsWhileTheStopIsSlow();
    testInstanceExitEndsTheWait();
    testKnownRefusalIsToldInWords();
    testEnvironmentReachesTheGame();
    testExitStatusIsReported();
    testSteamWaitsForReadiness();
    testDesktopSteamGameNeedsNoSessionWindow();
    testSteamUpdateKeepsTheShellUp();
    testSteamLaunchSpansSetupAndGap();
    testSteamLaunchErrorIsTheFailure();
    testSteamRunningGameIsReturnedTo();
    testShellWaitsForTheWindow();
    testWrappedGameIsAskedAboutByItsGroup();
    testWhatAGameLeavesBehindDoesNotHoldIt();
    testAWindowInTheGroupHoldsTheGame();
    testFirstFrameEndsTheCard();
    testPictureGoneBringsTheCardBack();
    testQuietGameTellsItsLog();
    testGameLeavingBeforeAWindowFails();
    testFailingProgramNamesItsStatus();
    testAPlaceIsReadiedBeforeItsSession();
    testAPlaceIsSetUpOnceWithNothingRunning();
    testSharedSessionOutlivesOneGame();
    testJoinDuringAStartSharesIt();
    testStoppedJoinEndsItsStart();
    testSteamBlockedAndFailedAreRefused();
    testSteamForceCloseKillsTheGameNotTheClient();
    testSteamForceCloseCancelsTheWait();
    testSteamForceCloseCancelsSteamsLaunch();
    testSteamLaunchAsksThePlayer();
    testSteamForceCloseWithUnreadLaunches();
    testEmptyHintIsRefusedPromptly();

    std::printf("handoff: all checks passed\n");
    return 0;
}
