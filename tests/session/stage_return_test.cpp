// A stage that ends and comes back under other names, another program's Gamescope holding the old
// ones: the window list, the input and a launch follow the stage, what openSU set on it is set
// again, and nothing of openSU's connects to the other. This program is the stage's Gamescope, its
// keeper and the other Gamescope too.
#include "session/game_stage.hpp"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <linux/input-event-codes.h>
#include <sys/wait.h>
#include <unistd.h>

#include "app/game_presentation.hpp"
#include "app/stage_front.hpp"
#include "fake_gamescope.hpp"
#include "launch/handoff.hpp"
#include "session/ei_input.hpp"
#include "session/game_stages.hpp"
#include "session/gamescope_windows.hpp"
#include "session/steam_window_hiding.hpp"
#include "support/fake_steam_gate.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using opensu::test::expect;
using opensu::test::fakeTitle;
using opensu::test::fakeWindow;

constexpr const char* otherRole = "--other-gamescope";
constexpr auto patience = 15s;
constexpr std::string_view frontProperty = "GAMESCOPECTRL_BASELAYER_WINDOW=";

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

/// What openSU sets on the stage, as the shell's loop keeps it.
class StageSettings {
  public:
    explicit StageSettings(const opensu::display::GameDisplaySource& stage)
        : steam_{stage}, presentation_{opensu::app::openPresentationOutput(true, stage)},
          front_{opensu::app::openStageFront(stage, [] {
              return std::vector<opensu::launch::ProcessId>{};
          })} {
        steam_.hide(true);
        presentation_->setOutput({.width = 800, .height = 600, .refreshHz = 120});
        presentation_->resize({.width = 320, .height = 200});
        presentation_->upscale({.filter = opensu::settings::ScalingFilter::Fsr, .sharpness = 7});
        presentation_->keepWindowSizes(true);
        presentation_->generate({.settings = {}, .dll = "/lossless.dll"});
    }

    /// The browser runs as `pid`.
    void browse(pid_t pid) {
        front_->wantBrowser({pid});
    }

    void turn() {
        steam_.service();
        presentation_->service();
        front_->service();
    }

    /// Takes turns until `gamescope-<number>` was told `property`.
    bool reaches(unsigned number, const std::string& property) {
        return waitUntil(
            [&] {
                turn();
                return ("\n" + slurp(opensu::test::fakeProperties(number)))
                           .find("\n" + property + "\n") != std::string::npos;
            },
            5s);
    }

  private:
    opensu::session::SteamWindowHiding steam_;
    std::unique_ptr<opensu::app::PresentationOutput> presentation_;
    std::unique_ptr<opensu::app::StageFront> front_;
};

/// The lines of `text` but those of the window in front.
std::vector<std::string> lastingSettings(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream in{text};
    for (std::string line; std::getline(in, line);) {
        if (!line.starts_with(frontProperty)) {
            lines.push_back(line);
        }
    }
    std::ranges::sort(lines);
    return lines;
}

std::string inFront(unsigned number) {
    return std::string{frontProperty} + std::to_string(fakeWindow(number));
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
    expect(windows.titleOf(fakeWindow(0)) == fakeTitle(0) && windows.titleOf(1).empty(),
           "it has its title, and one not listed has none");
    expect(keyReaches(input, 0), "a key reaches the stage");
    expect(launch(handoff).display == ":90 gamescope-0 gamescope-0-ei\n",
           "a game is launched on the stage");

    StageSettings settings{stage.source()};
    settings.browse(upPid(0));
    expect(settings.reaches(0, inFront(0)), "the browser's window is held in front");
    expect(settings.reaches(0, "GAMESCOPE_FRAMEGEN=1"), "the stage generates frames");
    const std::vector<std::string> told = lastingSettings(slurp(opensu::test::fakeProperties(0)));

    fs::remove(opensu::test::fakeClients(0));
    fs::remove(opensu::test::fakeKeys(0));
    fs::remove(opensu::test::fakeProperties(0));
    const pid_t ending = upPid(0);
    const OtherGamescope other{self};
    expect(kill(ending, SIGTERM) == 0, "the stage is ended");
    expect(waitUntil([&] {
               return upPid(0) == other.pid();
           }),
           "another Gamescope takes the old name");
    expect(kill(ending, 0) == 0, "while the stage's is still ending");
    static_cast<void>(windows.focused());
    settings.turn();
    expect(!fs::exists(opensu::test::fakeClients(0)) &&
               !fs::exists(opensu::test::fakeProperties(0)),
           "a lost connection is not opened to it");
    expect(!stage.display(), "a stage whose Gamescope let go of its name has no names");

    // Longer than a lost connection waits before it is tried again.
    static_cast<void>(waitUntil(
        [&] {
            static_cast<void>(windows.focused());
            settings.turn();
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
    expect(windows.titleOf(fakeWindow(1)) == fakeTitle(1) && windows.titleOf(fakeWindow(0)).empty(),
           "so are the titles");
    expect(keyReaches(input, 1), "a key reaches the returned stage");
    expect(launch(handoff).display == ":91 gamescope-1 gamescope-1-ei\n",
           "a game is launched on the returned stage");
    expect(settings.reaches(1, "GAMESCOPE_HIDE_STEAM_CLIENT=1"),
           "Steam's windows are hidden on the returned stage");
    expect(settings.reaches(1, "GAMESCOPE_FRAMEGEN=1"), "the returned stage generates frames");
    settings.browse(upPid(1));
    expect(settings.reaches(1, inFront(1)), "the browser's window is held in front there");
    const std::string toldAgain = slurp(opensu::test::fakeProperties(1));
    expect(lastingSettings(toldAgain) == told, "the returned stage is told all of it, once");
    expect(toldAgain.find("GAMESCOPE_FRAMEGEN=1") > toldAgain.find("GAMESCOPE_FRAMEGEN_DLL="),
           "what starts the generator comes last");
    expect(toldAgain.find("GAMESCOPE_OUTPUT_MODE=") <
               toldAgain.find("GAMESCOPE_XWAYLAND_MODE_CONTROL="),
           "the screen's size comes before the games' screen, which it bounds");
    expect(toldAgain.find(inFront(0)) == std::string::npos,
           "no window of the ended stage is held in front");
    expect(!fs::exists(opensu::test::fakeClients(0)) && !fs::exists(opensu::test::fakeKeys(0)) &&
               !fs::exists(opensu::test::fakeProperties(0)),
           "nothing was asked of the other Gamescope, typed into it or set on it");
    return 0;
}

/// A game with a stage of its own is launched there and shown while it is in front; the shared one
/// goes on beside it, and is what shows once the game is over.
int givesAGameItsOwnStage(const std::string& self) {
    const fs::path runtime = fs::path{OPENSU_TEST_SCRATCH} / "stage-own";
    fs::remove_all(runtime);
    fs::create_directories(runtime);
    fs::permissions(runtime, fs::perms::owner_all);
    setenv("XDG_RUNTIME_DIR", runtime.c_str(), 1);
    std::ofstream{mayReturn()} << '\n';

    const std::string session = "opensu-test-own-" + std::to_string(getpid());
    opensu::session::GameStages stages{{.session = session,
                                        .gamescope = self,
                                        .logDir = runtime,
                                        .runtimeDir = runtime,
                                        .containment = opensu::launch::Containment::keeper,
                                        .output = {.width = 640, .height = 480},
                                        .restarts = {}}};
    expect(stages.waitForShared(patience), "the shared stage comes up");
    opensu::session::GamescopeWindows inFront{stages.front()};
    expect(inFront.focused() == fakeWindow(0), "the shared stage shows while no game does");

    opensu::test::FakeSteamGate steam;
    opensu::launch::Handoff handoff{{"/usr/bin", "/bin"},
                                    session,
                                    steam,
                                    nullptr,
                                    runtime / "games",
                                    opensu::launch::Containment::keeper,
                                    stages.shared(),
                                    &stages};
    stages.show("test:names");
    std::jthread playing{[&handoff] {
        expect(launch(handoff).display == ":91 gamescope-1 gamescope-1-ei\n",
               "the game is launched on a stage of its own");
    }};
    expect(waitUntil([&] {
               return inFront.focused() == fakeWindow(1);
           }),
           "its stage shows while it is in front");
    stages.show("");
    expect(waitUntil([&] {
               return inFront.focused() == fakeWindow(0);
           }),
           "the shared one shows while another is");
    playing.join();
    expect(!fs::exists(opensu::test::fakeSocket(1)), "the game's stage ends with it");
    expect(inFront.focused() == fakeWindow(0), "the shared stage goes on");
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
        static_cast<void>(waitUntil([] {
            return !fs::exists(opensu::test::fakeSocket(0));
        }));
        return opensu::test::runFakeGamescope({});
    }
    if (role == "--stage-keeper" && argc > 3) {
        return opensu::session::runStageKeeper(argv[2], opensu::test::displayFromFake(),
                                               std::stoi(argv[3]));
    }
    const std::string self = fs::read_symlink("/proc/self/exe").string();
    const int followed = followsTheStage(self);
    return followed != 0 ? followed : givesAGameItsOwnStage(self);
} catch (...) {
    return opensu::test::escaped();
}
