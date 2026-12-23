// A stage that ends and comes back under other names, another program's Gamescope holding the old
// ones: the window list, the input and a launch follow the stage, and nothing of openSU's connects
// to the other. This program is the stage's Gamescope, its keeper and the other Gamescope too.
#include "session/game_stage.hpp"

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <linux/input-event-codes.h>
#include <sys/wait.h>
#include <unistd.h>

#include "fake_gamescope.hpp"
#include "launch/handoff.hpp"
#include "session/ei_input.hpp"
#include "session/gamescope_windows.hpp"
#include "support/fake_steam_gate.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using opensu::test::expect;
using opensu::test::fakeWindow;

constexpr const char* otherRole = "--other-gamescope";
constexpr auto patience = 15s;

fs::path runtimeDir() {
    return std::getenv("XDG_RUNTIME_DIR");
}

/// Lets the stage's Gamescope start again, which waits so that the other one is up before it.
fs::path mayReturn() {
    return runtimeDir() / "may-return";
}

std::string slurp(const fs::path& path) {
    std::ifstream in{path};
    return std::string{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

bool waitUntil(const std::function<bool()>& holds, std::chrono::milliseconds limit = patience) {
    const auto until = std::chrono::steady_clock::now() + limit;
    while (!holds()) {
        if (std::chrono::steady_clock::now() >= until) {
            return false;
        }
        std::this_thread::sleep_for(20ms);
    }
    return true;
}

pid_t upPid(unsigned number) {
    pid_t pid = -1;
    std::ifstream{opensu::test::fakeUp(number)} >> pid;
    return pid;
}

/// The other program's Gamescope, ended on scope exit.
class OtherGamescope {
  public:
    explicit OtherGamescope(const std::string& self) : pid_{fork()} {
        if (pid_ == 0) {
            execl(self.c_str(), self.c_str(), otherRole, nullptr);
            _exit(127);
        }
    }
    ~OtherGamescope() {
        kill(pid_, SIGKILL);
        waitpid(pid_, nullptr, 0);
    }
    OtherGamescope(const OtherGamescope&) = delete;
    OtherGamescope& operator=(const OtherGamescope&) = delete;

    [[nodiscard]] pid_t pid() const {
        return pid_;
    }

  private:
    pid_t pid_;
};

struct Launched {
    std::string display;
    std::string failure;
};

/// Launches a game through `handoff` that writes down the display it was given.
Launched launch(opensu::launch::Handoff& handoff) {
    const fs::path seen = runtimeDir() / "seen";
    fs::remove(seen);
    opensu::library::Game game;
    game.id = "test:names";
    game.source = opensu::library::Source::Epic;
    game.title = "Names";
    game.processHint = seen.string();
    game.launch.program = "/bin/sh";
    game.launch.args = {"-c",
                        R"(echo "$DISPLAY $WAYLAND_DISPLAY $LIBEI_SOCKET" > "$0"; exec sleep 1)",
                        seen.string()};
    opensu::launch::Handoff::Run run{handoff};
    Launched launched;
    static_cast<void>(handoff.start(run, game,
                                    {.hide =
                                         [] {
                                         },
                                     .show =
                                         [] {
                                         },
                                     .progress = {},
                                     .question = {},
                                     .ended = {},
                                     .shown = {},
                                     .embedded = {}},
                                    {}, launched.failure));
    launched.display = slurp(seen);
    return launched;
}

/// Taps A until `gamescope-<number>` writes it down.
bool keyReaches(opensu::session::EiInput& input, unsigned number) {
    return waitUntil([&] {
        input.key(KEY_A, true);
        input.key(KEY_A, false);
        input.flush();
        return slurp(opensu::test::fakeKeys(number)).find("30 down") != std::string::npos;
    });
}

int followsTheStage(const std::string& self) {
    const fs::path runtime = fs::path{OPENSU_TEST_SCRATCH} / "stage-return";
    fs::remove_all(runtime);
    fs::create_directories(runtime);
    fs::permissions(runtime, fs::perms::owner_all);
    setenv("XDG_RUNTIME_DIR", runtime.c_str(), 1);

    opensu::session::GameStage stage{{.session = "opensu-test-return-" + std::to_string(getpid()),
                                      .gamescope = self,
                                      .logDir = runtime,
                                      .runtimeDir = runtime,
                                      .containment = opensu::launch::Containment::keeper,
                                      .output = {.width = 640, .height = 480},
                                      .restarts = {}}};
    const auto first = stage.waitForDisplay(patience);
    expect(first && first->waylandDisplay == "gamescope-0", "the stage takes the first free name");

    opensu::session::GamescopeWindows windows{stage.source()};
    opensu::session::EiInput input{stage.source(), opensu::session::EiInput::pictureClient};
    opensu::test::FakeSteamGate steam;
    opensu::launch::Handoff handoff{{"/usr/bin", "/bin"},
                                    "opensu-test-return-" + std::to_string(getpid()),
                                    steam,
                                    nullptr,
                                    runtime / "games",
                                    opensu::launch::Containment::keeper,
                                    stage.source()};
    expect(windows.focused() == fakeWindow(0), "the stage's window is listed");
    expect(keyReaches(input, 0), "a key reaches the stage");
    expect(launch(handoff).display == ":90 gamescope-0 gamescope-0-ei\n",
           "a game is launched on the stage");

    expect(kill(upPid(0), SIGKILL) == 0, "the stage is ended");
    expect(waitUntil([&] {
               return !stage.display();
           }),
           "an ended stage has no names");
    fs::remove(opensu::test::fakeClients(0));
    fs::remove(opensu::test::fakeKeys(0));
    const OtherGamescope other{self};
    expect(waitUntil([&] {
               return upPid(0) == other.pid();
           }),
           "another Gamescope takes the old name");

    // Longer than a lost connection waits before it is tried again.
    static_cast<void>(waitUntil(
        [&] {
            static_cast<void>(windows.focused());
            input.key(KEY_A, true);
            input.flush();
            return false;
        },
        1500ms));
    expect(launch(handoff).failure == opensu::display::displayAway,
           "nothing is launched while the stage is away");

    std::ofstream{mayReturn()} << '\n';
    const auto second = stage.waitForDisplay(patience);
    expect(second && second->waylandDisplay == "gamescope-1", "the stage is back by another name");
    expect(waitUntil([&] {
               return windows.focused() == fakeWindow(1);
           }),
           "the window list is the returned stage's");
    expect(keyReaches(input, 1), "a key reaches the returned stage");
    expect(launch(handoff).display == ":91 gamescope-1 gamescope-1-ei\n",
           "a game is launched on the returned stage");
    expect(!fs::exists(opensu::test::fakeClients(0)) && !fs::exists(opensu::test::fakeKeys(0)),
           "nothing was asked of the other Gamescope or typed into it");
    return 0;
}

/// The stage's Gamescope, run as `GameStage` runs it: `--backend ... -- program args...`.
int beTheStage(std::span<char* const> args) {
    if (fs::exists(opensu::test::fakeUp(0))) {
        static_cast<void>(waitUntil([] {
            return fs::exists(mayReturn());
        }));
    }
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (std::string_view{args[i]} == "--") {
            return opensu::test::runFakeGamescope(args.subspan(i + 1));
        }
    }
    return 1;
}

} // namespace

int main(int argc, char** argv) try {
    const std::span<char* const> args{argv, static_cast<std::size_t>(argc)};
    const std::string_view role = argc > 1 ? argv[1] : "";
    if (role == "--backend") {
        return beTheStage(args);
    }
    if (role == otherRole) {
        return opensu::test::runFakeGamescope({});
    }
    if (role == "--stage-keeper" && argc > 3) {
        return opensu::session::runStageKeeper(argv[2], opensu::test::displayFromFake(),
                                               std::stoi(argv[3]));
    }
    return followsTheStage(fs::read_symlink("/proc/self/exe").string());
} catch (...) {
    return opensu::test::escaped();
}
