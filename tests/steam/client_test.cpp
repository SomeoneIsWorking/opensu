// The Steam client opensu owns, against a fake home and a fake `steam` program run
// in real systemd scopes. Every wait is bounded. Its orphans are of a scope family of its own run,
// which no openSU or other run looks at, and every fake ends when the test does, so no scope
// outlives it and none holds the test's output open.
#include "steam/client.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include <csignal>
#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#include "launch/command.hpp"
#include "launch/procfs.hpp"
#include "steam/orphaned_steam.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using opensu::launch::SteamState;
using opensu::steam::Client;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

constexpr const char* logonLine = "[2026-10-06 19:56:14] [Logged On, 4, 7] [U:1:71770072] "
                                  "RecvMsgClientLogOnResponse() : processing complete";

enum class Mode : std::uint8_t {
    /// Logs on after a second, writing the line in two pieces, then runs until -shutdown.
    Ready,
    /// Never logs on; runs until -shutdown.
    Slow,
    /// Exits at once.
    Exits,
    /// Logs on, and ignores -shutdown.
    Stubborn,
};

/// In a forked child about to run a sleeper: killed when the test ends, and off the test's
/// output, which ctest reads to its end.
void detachOutput() {
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    const int null = open("/dev/null", O_WRONLY);
    if (null < 0) {
        _exit(127);
    }
    dup2(null, STDOUT_FILENO);
    dup2(null, STDERR_FILENO);
    close(null);
}

/// Counts the fixtures of this run, so each gets a scope name of its own.
int fixtures = 0;

/// The orphan scope family of this run: `<family><pid>-steam.scope`.
std::string orphanFamily() {
    return "opensu-test-" + std::to_string(getpid()) + "-orphan-";
}

struct Fixture {
    fs::path base;
    fs::path home;
    fs::path bin;
    fs::path pidFile;
    /// The session bus address the fake steam was started with.
    fs::path busFile;
    fs::path log;
    std::string session;

    explicit Fixture(Mode mode) {
        const std::string name = std::to_string(getpid()) + "-" + std::to_string(fixtures++);
        base = fs::path{OPENSU_TEST_SCRATCH} / ("opensu-steam-client-test-" + name);
        fs::remove_all(base);
        home = base / "home";
        bin = base / "bin";
        pidFile = base / "steam.pid";
        busFile = base / "steam.bus";
        log = home / ".steam" / "steam" / "logs" / "connection_log.txt";
        session = "opensu-test-" + name;
        fs::create_directories(log.parent_path());
        fs::create_directories(bin);

        // A logon from before this client started, which must not count.
        std::ofstream{log} << logonLine << "\n";

        std::string body = "#!/bin/sh\n";
        if (mode != Mode::Stubborn) {
            body += "if [ \"$1\" = \"-shutdown\" ]; then kill $(cat \"" + pidFile.string() +
                    "\"); exit 0; fi\n";
        } else {
            body += "if [ \"$1\" = \"-shutdown\" ]; then exit 0; fi\n";
        }
        if (mode == Mode::Exits) {
            body += "exit 1\n";
        } else {
            body += "echo $$ > \"" + pidFile.string() + "\"\n";
            body += "echo $$ > \"" + (home / ".steam" / "steam.pid").string() + "\"\n";
            body += "echo \"$DBUS_SESSION_BUS_ADDRESS\" > \"" + busFile.string() + "\"\n";
            if (mode != Mode::Slow) {
                body += "sleep 1\n"
                        "printf '%s' '[2026-10-06 19:56:14] [Logged On, 4, 7] [U:1:7] Recv' >> \"" +
                        log.string() +
                        "\"\n"
                        "sleep 0.3\n"
                        "echo 'MsgClientLogOnResponse() : processing complete' >> \"" +
                        log.string() + "\"\n";
            }
            // Runs until -shutdown or the test ends.
            body += "exec >/dev/null 2>&1\nwhile kill -0 " + std::to_string(getpid()) +
                    "; do sleep 0.2; done\n";
        }
        const fs::path program = bin / "steam";
        std::ofstream{program} << body;
        fs::permissions(program, fs::perms::owner_all);
    }

    ~Fixture() {
        fs::remove_all(base);
    }

    /// Nothing listens on DevTools port 1, so no real Steam is asked.
    Client::Options options() const {
        return Client::Options{.home = home,
                               .executablePath = {bin},
                               .session = session,
                               .orphanFamily = orphanFamily(),
                               .devToolsPort = 1,
                               .containment = opensu::launch::chooseContainment()};
    }

    std::string unit() const {
        return session + "-steam.scope";
    }
};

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

bool scopeActive(const std::string& unit) {
    return opensu::launch::runCommand("systemctl", {"--user", "is-active", "--quiet", unit},
                                      std::chrono::seconds{20}) == 0;
}

bool alive(pid_t pid) {
    std::ifstream in{"/proc/" + std::to_string(pid) + "/stat"};
    std::string text;
    std::getline(in, text);
    const std::size_t close = text.rfind(')');
    return close != std::string::npos && close + 2 < text.size() && text[close + 2] != 'Z';
}

pid_t recordedPid(const fs::path& file) {
    std::ifstream in{file};
    long value = 0;
    in >> value;
    return static_cast<pid_t>(value);
}

const auto never = [] {
    return false;
};

/// Initializing, then Ready once a logon is logged after the start; then a graceful
/// shutdown ends the scope.
void testReadyThenShutdown() {
    const Fixture fixture{Mode::Ready};
    Client client{fixture.options()};
    expect(client.state() == SteamState::Stopped, "a new client is stopped");
    client.start(Client::Mode::Managed);
    expect(client.state() == SteamState::Initializing, "a started client is initializing");
    expect(scopeActive(fixture.unit()), "steam runs in the session's scope");
    expect(waitUntil(
               [&fixture] {
                   std::error_code ec;
                   return fs::file_size(fixture.busFile, ec) > 1 && !ec;
               },
               std::chrono::seconds{10}),
           "steam reports its session bus");
    {
        std::ifstream in{fixture.busFile};
        std::string address;
        std::getline(in, address);
        const char* desktop = std::getenv("DBUS_SESSION_BUS_ADDRESS");
        expect(desktop != nullptr && address == desktop,
               "steam runs on the desktop's session bus, where its tray icon works");
    }

    // The log already held a logon line; only one logged after the start counts.
    std::this_thread::sleep_for(std::chrono::milliseconds{700});
    expect(client.state() == SteamState::Initializing, "an old logon line does not make it ready");

    expect(client.waitReady(std::chrono::seconds{30}, never) == SteamState::Ready,
           "the logon appended after the start makes it ready");
    expect(client.state() == SteamState::Ready, "the state reads ready");
    const pid_t steam = recordedPid(fixture.pidFile);
    expect(steam > 0 && alive(steam), "the fake steam is running");

    const Clock::time_point began = Clock::now();
    client.shutdown();
    expect(Clock::now() - began < std::chrono::seconds{15}, "a graceful shutdown is quick");
    expect(client.state() == SteamState::Stopped, "a shut down client is stopped");
    expect(!scopeActive(fixture.unit()), "the scope is gone");
    expect(waitUntil(
               [steam] {
                   return !alive(steam);
               },
               std::chrono::seconds{5}),
           "steam is gone");
}

/// A steam that exits at once is a failure.
void testExitIsAFailure() {
    const Fixture fixture{Mode::Exits};
    Client client{fixture.options()};
    client.start(Client::Mode::Managed);
    expect(client.waitReady(std::chrono::seconds{30}, never) == SteamState::Failed,
           "a steam that exits fails");
    expect(client.state() == SteamState::Failed, "the state reads failed");
}

/// No `steam` to run is a failure too.
void testMissingSteamIsAFailure() {
    const Fixture fixture{Mode::Ready};
    Client::Options options = fixture.options();
    options.executablePath = {};
    Client client{options};
    client.start(Client::Mode::Managed);
    expect(client.state() == SteamState::Failed, "no steam program fails");
}

/// With no `steam` on the path, the `steam.sh` in the user's own Steam install starts the client.
void testSteamShInTheInstallStarts() {
    const Fixture fixture{Mode::Ready};
    const fs::path root = fixture.home / ".local" / "share" / "Steam";
    fs::create_directories(root / "steamapps");
    fs::create_directories(root / "config");
    fs::copy_file(fixture.bin / "steam", root / "steam.sh");
    Client::Options options = fixture.options();
    options.executablePath = {};
    Client client{options};
    expect(client.program() == root / "steam.sh", "the install's steam.sh is the launcher");
    client.start(Client::Mode::Managed);
    expect(client.waitReady(std::chrono::seconds{30}, never) == SteamState::Ready,
           "Steam started through steam.sh signs on");
    client.shutdown();
}

/// A client running outside opensu blocks, and nothing is started.
void testDesktopSteamBlocks() {
    const Fixture fixture{Mode::Ready};
    const pid_t desktop = fork();
    expect(desktop >= 0, "fork");
    if (desktop == 0) {
        detachOutput();
        execl("/bin/sleep", "sleep", "60", static_cast<char*>(nullptr));
        _exit(127);
    }
    std::ofstream{fixture.home / ".steam" / "steam.pid"} << desktop;

    Client client{fixture.options()};
    client.start(Client::Mode::Managed);
    expect(client.state() == SteamState::Blocked, "a desktop Steam blocks");
    expect(client.waitReady(std::chrono::seconds{5}, never) == SteamState::Blocked,
           "waiting on a blocked client returns at once");
    expect(!scopeActive(fixture.unit()), "no scope was started");
    expect(!fs::exists(fixture.pidFile), "the fake steam never ran");

    kill(desktop, SIGKILL);
    waitpid(desktop, nullptr, 0);
}

/// A scope of an openSU that no longer exists, holding the fake steam; the returned pid is the
/// scope's main process and must be reaped by the caller.
pid_t startOrphan(const Fixture& fixture, const std::string& unit) {
    const pid_t child = fork();
    expect(child >= 0, "fork");
    if (child == 0) {
        detachOutput();
        const std::string name = "--unit=" + unit;
        const std::string steam = (fixture.bin / "steam").string();
        execlp("systemd-run", "systemd-run", "--user", "--scope", "--collect", "--quiet",
               name.c_str(), "--", steam.c_str(), static_cast<char*>(nullptr));
        _exit(127);
    }
    expect(waitUntil(
               [&fixture] {
                   return recordedPid(fixture.pidFile) > 0;
               },
               std::chrono::seconds{10}),
           "the orphan's steam runs");
    return child;
}

/// A pid that belonged to a process that has been reaped.
pid_t deadPid() {
    const pid_t child = fork();
    expect(child >= 0, "fork");
    if (child == 0) {
        _exit(0);
    }
    waitpid(child, nullptr, 0);
    return child;
}

/// A `opensu` executable that sleeps, standing in for another live openSU to every
/// observer. It starts through a symlink named `AppRun`, as the AppImage does, which names its
/// `comm` but not its executable. The caller kills and reaps it.
pid_t startLiveOpenSU(const Fixture& fixture) {
    const fs::path live = fixture.base / "live";
    fs::create_directories(live);
    fs::copy_file("/bin/sleep", live / "opensu", fs::copy_options::overwrite_existing);
    fs::remove(live / "AppRun");
    fs::create_symlink("opensu", live / "AppRun");
    const pid_t openSU = fork();
    expect(openSU >= 0, "fork");
    if (openSU == 0) {
        const std::string program = (live / "AppRun").string();
        detachOutput();
        execl(program.c_str(), "AppRun", "120", static_cast<char*>(nullptr));
        _exit(127);
    }
    expect(waitUntil(
               [openSU] {
                   return opensu::launch::procfs::executableName(openSU) == "opensu";
               },
               std::chrono::seconds{5}),
           "the stand-in live " OPENSU_DISPLAY_NAME " runs");
    return openSU;
}

/// A Steam left in `<family><dead pid>-steam.scope` is ended on start instead of blocking it,
/// and a scope of a live openSU or of this process is left alone.
void testOrphanedScopeIsEnded() {
    const Fixture fixture{Mode::Ready};
    const opensu::steam::OrphanedSteam orphans{fixture.home, orphanFamily()};
    const std::string orphan = orphanFamily() + std::to_string(deadPid()) + "-steam.scope";
    const pid_t orphanSteam = startOrphan(fixture, orphan);
    const pid_t orphanPid = recordedPid(fixture.pidFile);
    expect(scopeActive(orphan), "the orphan scope is up");
    expect(orphans.find() == std::vector<std::string>{orphan},
           "only the dead " OPENSU_DISPLAY_NAME "'s scope is an orphan");

    const Fixture live{Mode::Slow};
    const pid_t openSU = startLiveOpenSU(live);
    const std::string owned = orphanFamily() + std::to_string(openSU) + "-steam.scope";
    const pid_t ownedSteam = startOrphan(live, owned);
    const std::string self = orphanFamily() + std::to_string(getpid()) + "-steam.scope";
    const Fixture own{Mode::Slow};
    const pid_t selfSteam = startOrphan(own, self);
    expect(orphans.find() == std::vector<std::string>{orphan},
           "a scope of a live " OPENSU_DISPLAY_NAME ", or of this one, is not an orphan");

    // Its pid file names the orphan's steam, which would have blocked the start.
    expect(fixture.pidFile != live.pidFile, "separate fixtures");
    Client client{fixture.options()};
    client.start(Client::Mode::Managed);
    expect(client.state() == SteamState::Initializing, "the orphan did not block the start");
    expect(!scopeActive(orphan), "the orphan scope is gone");
    waitpid(orphanSteam, nullptr, 0);
    expect(!alive(orphanPid), "the orphan's steam is gone");
    expect(scopeActive(owned), "the live " OPENSU_DISPLAY_NAME "'s scope is untouched");
    expect(scopeActive(self), "its own scope is untouched");
    expect(scopeActive(fixture.unit()), "a new scope runs steam");

    client.shutdown();
    expect(opensu::launch::runCommand("systemctl", {"--user", "stop", owned},
                                      std::chrono::seconds{20}) == 0,
           "the test scope stops");
    waitpid(ownedSteam, nullptr, 0);
    expect(opensu::launch::runCommand("systemctl", {"--user", "stop", self},
                                      std::chrono::seconds{20}) == 0,
           "its own scope stops");
    waitpid(selfSteam, nullptr, 0);
    kill(openSU, SIGKILL);
    waitpid(openSU, nullptr, 0);
}

/// A wait ends on its timeout and on cancellation, still initializing.
void testWaitIsBounded() {
    const Fixture fixture{Mode::Slow};
    Client client{fixture.options()};
    client.start(Client::Mode::Managed);

    Clock::time_point began = Clock::now();
    expect(client.waitReady(std::chrono::milliseconds{300}, never) == SteamState::Initializing,
           "a wait that times out reports initializing");
    expect(Clock::now() - began < std::chrono::seconds{3}, "the timeout holds");

    std::atomic<bool> cancel{false};
    std::thread canceller{[&cancel] {
        std::this_thread::sleep_for(std::chrono::milliseconds{300});
        cancel.store(true);
    }};
    began = Clock::now();
    expect(client.waitReady(std::chrono::seconds{60},
                            [&cancel] {
                                return cancel.load();
                            }) == SteamState::Initializing,
           "a cancelled wait reports initializing");
    expect(Clock::now() - began < std::chrono::seconds{5}, "cancellation is prompt");
    canceller.join();
}

/// A steam that ignores -shutdown is stopped with its scope once the wait is over.
void testStubbornSteamIsStopped() {
    const Fixture fixture{Mode::Stubborn};
    Client client{fixture.options()};
    client.start(Client::Mode::Managed);
    expect(client.waitReady(std::chrono::seconds{30}, never) == SteamState::Ready, "it logs on");
    const pid_t steam = recordedPid(fixture.pidFile);

    const Clock::time_point began = Clock::now();
    client.shutdown();
    const auto took = Clock::now() - began;
    expect(took >= opensu::steam::shutdownWait - std::chrono::seconds{1},
           "a steam that does not exit is waited for");
    expect(took < opensu::steam::shutdownWait + std::chrono::seconds{15}, "the bound holds");
    expect(!scopeActive(fixture.unit()), "the scope is gone");
    expect(waitUntil(
               [steam] {
                   return !alive(steam);
               },
               std::chrono::seconds{5}),
           "steam is gone");
}

/// Destroying a running client shuts it down.
void testDestructorShutsDown() {
    const Fixture fixture{Mode::Slow};
    {
        Client client{fixture.options()};
        client.start(Client::Mode::Managed);
        expect(scopeActive(fixture.unit()), "the scope is up");
    }
    expect(!scopeActive(fixture.unit()), "destroying the client ended the scope");
}

/// A process named `steam` that sleeps, standing in for the desktop's Steam; its pid file is
/// written. The caller kills and reaps it.
pid_t startDesktopSteam(const Fixture& fixture) {
    const fs::path desk = fixture.base / "desktop";
    fs::create_directories(desk);
    fs::copy_file("/bin/sleep", desk / "steam", fs::copy_options::overwrite_existing);
    const pid_t desktop = fork();
    expect(desktop >= 0, "fork");
    if (desktop == 0) {
        const std::string program = (desk / "steam").string();
        detachOutput();
        execl(program.c_str(), "steam", "60", static_cast<char*>(nullptr));
        _exit(127);
    }
    std::ofstream{fixture.home / ".steam" / "steam.pid"} << desktop;
    expect(waitUntil(
               [desktop] {
                   std::ifstream comm{"/proc/" + std::to_string(desktop) + "/comm"};
                   std::string name;
                   std::getline(comm, name);
                   return name == "steam";
               },
               std::chrono::seconds{5}),
           "the stand-in desktop Steam runs");
    return desktop;
}

/// Normal attaches to the desktop's running Steam: ready at once, nothing started, and the
/// desktop's Steam outlives the client.
void testNormalAttachesToTheDesktopSteam() {
    const Fixture fixture{Mode::Ready};
    const pid_t desktop = startDesktopSteam(fixture);
    Client client{fixture.options()};
    client.start(Client::Mode::Normal);
    expect(client.state() == SteamState::Ready, "the desktop Steam is attached to at once");
    expect(!client.showsInSession(), "its games show on the desktop");
    expect(!scopeActive(fixture.unit()), "no scope was started");
    expect(!fs::exists(fixture.pidFile), "no second steam ran");
    client.shutdown();
    expect(client.state() == SteamState::Stopped, "the client stops watching");
    expect(alive(desktop), "the desktop Steam keeps running");
    kill(desktop, SIGKILL);
    waitpid(desktop, nullptr, 0);
}

/// A run that may not start Steam decides and does nothing, in either mode.
void testHiddenRunStartsNothing() {
    const Fixture fixture{Mode::Ready};
    Client::Options options = fixture.options();
    options.mayStart = false;
    {
        Client client{options};
        client.start(Client::Mode::Managed);
        expect(client.state() == SteamState::Stopped, "managed: nothing is started");
        expect(!scopeActive(fixture.unit()), "managed: no scope");
    }
    const pid_t desktop = startDesktopSteam(fixture);
    {
        Client client{options};
        client.start(Client::Mode::Normal);
        expect(client.state() == SteamState::Stopped, "normal: the desktop Steam is not attached");
    }
    expect(!fs::exists(fixture.pidFile), "the fake steam never ran");
    kill(desktop, SIGKILL);
    waitpid(desktop, nullptr, 0);
}

/// With no desktop Steam running, Normal starts nothing of its own.
void testNormalStartsNothing() {
    const Fixture fixture{Mode::Ready};
    Client client{fixture.options()};
    client.start(Client::Mode::Normal);
    expect(client.state() == SteamState::Stopped, "normal starts no Steam of its own");
    expect(!scopeActive(fixture.unit()), "no scope was started");
    expect(!fs::exists(fixture.pidFile), "no steam ran");
    client.shutdown();
    expect(client.state() == SteamState::Stopped, "and it stops clean");
}

} // namespace

int main() try {
    fs::create_directories(OPENSU_TEST_SCRATCH);
    testReadyThenShutdown();
    testExitIsAFailure();
    testMissingSteamIsAFailure();
    testSteamShInTheInstallStarts();
    testDesktopSteamBlocks();
    testWaitIsBounded();
    testDestructorShutsDown();
    testStubbornSteamIsStopped();
    testOrphanedScopeIsEnded();
    testNormalAttachesToTheDesktopSteam();
    testHiddenRunStartsNothing();
    testNormalStartsNothing();
    std::printf("steam client: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
