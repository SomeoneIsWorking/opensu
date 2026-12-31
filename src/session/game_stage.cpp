#include "game_stage.hpp"

#include <cerrno>
#include <chrono>
#include <format>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include <poll.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "fileio/atomic_write.hpp"
#include "fileio/read_whole.hpp"
#include "gamescope.hpp"
#include "launch/orphaned_scopes.hpp"
#include "launch/process_id.hpp"
#include "launch/process_launcher.hpp"
#include "lucent/log.h"

namespace opensu::session {
namespace {

/// The stage's scope is `<session><stageSuffix>`.
constexpr std::string_view stageSuffix = "-stage.scope";
/// The keeper's report is `<runtime dir>/<session><reportSuffix>`.
constexpr std::string_view reportSuffix = "-stage";
/// Between that and the name of a game's own stage.
constexpr std::string_view named = "-stage-";
namespace fs = std::filesystem;

constexpr std::string_view x11Key = "DISPLAY";
constexpr std::string_view waylandKey = "GAMESCOPE_WAYLAND_DISPLAY";
constexpr std::string_view eiKey = "LIBEI_SOCKET";
constexpr auto poll = std::chrono::milliseconds{200};

std::vector<std::string> stageArgs(const display::Output& output, const std::string& self,
                                   const fs::path& report) {
    std::vector<std::string> args{"--backend", "headless",
                                  "-W",        std::to_string(output.width),
                                  "-H",        std::to_string(output.height)};
    if (output.refreshHz > 0) {
        args.emplace_back("-r");
        args.push_back(std::to_string(output.refreshHz));
    }
    // Its children get its socket as WAYLAND_DISPLAY, so a Wayland game opens there.
    args.emplace_back("--expose-wayland");
    args.emplace_back("--");
    args.push_back(self);
    args.emplace_back("--stage-keeper");
    args.push_back(report.string());
    args.push_back(std::to_string(launch::ownProcessId()));
    return args;
}

/// A connection to `stage` that asks nothing of it; null when it is gone already.
std::unique_ptr<WaylandLink> watch(const GameDisplay& stage) {
    try {
        return std::make_unique<WaylandLink>(stage.waylandDisplay, "to see the stage end", 0);
    } catch (const std::runtime_error& gone) {
        lucent::warn("stage", "the stage ended as it came up: {}", gone.what());
        return nullptr;
    }
}

/// `<session>-stage`, or `<session>-stage-<name>` for a game's own.
std::string stageName(const GameStage::Options& options) {
    return options.name.empty() ? options.session + std::string{reportSuffix}
                                : options.session + std::string{named} + options.name;
}

} // namespace

bool writeStageReport(const fs::path& report, const GameDisplay& display) {
    const std::string bytes =
        std::format("{}={}\n{}={}\n{}={}\n", x11Key, display.x11Display, waylandKey,
                    display.waylandDisplay, eiKey, display.eiSocket);
    std::string error;
    if (!fileio::writeWhole(report, bytes, error)) {
        lucent::error("stage", "cannot write the stage's report {}: {}", report.string(), error);
        return false;
    }
    return true;
}

std::optional<GameDisplay> readStageReport(const fs::path& report) {
    std::string error;
    const std::optional<std::string> bytes = fileio::readWhole(report, error);
    if (!bytes) {
        return std::nullopt;
    }
    GameDisplay display;
    std::istringstream lines{*bytes};
    for (std::string line; std::getline(lines, line);) {
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string_view key = std::string_view{line}.substr(0, equals);
        std::string value = line.substr(equals + 1);
        if (key == x11Key) {
            display.x11Display = std::move(value);
        } else if (key == waylandKey) {
            display.waylandDisplay = std::move(value);
        } else if (key == eiKey) {
            display.eiSocket = std::move(value);
        }
    }
    if (display.x11Display.empty() || display.waylandDisplay.empty()) {
        return std::nullopt;
    }
    return display;
}

int runStageKeeper(const fs::path& report, const GameDisplay& display, launch::ProcessId owner) {
    if (!writeStageReport(report, display)) {
        return 1;
    }
    // The stage's scope stopping ends it with SIGTERM; an openSU that died ends it here.
    const int ownerFd = static_cast<int>(::syscall(SYS_pidfd_open, owner, 0));
    if (ownerFd < 0) {
        lucent::warn("stage", "openSU {} is gone; ending the stage", owner);
        return 0;
    }
    pollfd watched{.fd = ownerFd, .events = POLLIN, .revents = 0};
    while (::poll(&watched, 1, -1) < 0 && errno == EINTR) {
    }
    ::close(ownerFd);
    std::error_code ec;
    fs::remove(report, ec);
    lucent::warn("stage", "openSU {} ended without stopping the stage; ending it", owner);
    return 0;
}

int removeLeftReports(const fs::path& runtimeDir) {
    const launch::OrphanedScopes left{std::string{launch::sessionFamily}};
    int removed = 0;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator{runtimeDir, ec}) {
        const std::string name = entry.path().filename().string();
        if (entry.is_regular_file(ec) && left.leftBehind(name, reportSuffix) &&
            fs::remove(entry.path(), ec)) {
            lucent::info("stage", "removed {}, left by an openSU that died", name);
            ++removed;
        }
    }
    return removed;
}

GameStage::GameStage(Options options)
    : options_{std::move(options)}, report_{options_.runtimeDir / stageName(options_)},
      keeper_{[this](const std::stop_token& stop) {
          keep(stop);
      }} {
}

std::optional<GameDisplay> GameStage::display() const {
    const std::scoped_lock lock{mutex_};
    if (!display_) {
        return std::nullopt;
    }
    watched_->dispatch();
    return watched_->lost() ? std::nullopt : display_;
}

display::GameDisplaySource GameStage::source() const {
    return display::GameDisplaySource{[this] {
        return display();
    }};
}

std::optional<GameDisplay> GameStage::waitForDisplay(std::chrono::milliseconds wait) {
    std::unique_lock lock{mutex_};
    reported_.wait_for(lock, wait, [this] {
        return display_.has_value() || gaveUp_;
    });
    return display_;
}

bool GameStage::gaveUp() const {
    const std::scoped_lock lock{mutex_};
    return gaveUp_;
}

void GameStage::keep(const std::stop_token& stop) {
    // A game's own stage left behind ends by its keeper.
    if (options_.name.empty()) {
        static_cast<void>(
            launch::OrphanedScopes{std::string{launch::sessionFamily}}.stopAll(stageSuffix));
        static_cast<void>(removeLeftReports(options_.runtimeDir));
    }
    RestartBudget budget{options_.restarts};
    while (runOnce(stop) && !stop.stop_requested()) {
        if (!budget.spend(RestartBudget::Clock::now())) {
            lucent::error("stage", "the stage ended {} times within {} s; giving up",
                          options_.restarts.restarts + 1, options_.restarts.window.count());
            break;
        }
        lucent::warn("stage", "the stage ended; starting it again");
    }
    const std::scoped_lock lock{mutex_};
    gaveUp_ = true;
    reported_.notify_all();
}

bool GameStage::takeReport() {
    std::optional<GameDisplay> display = readStageReport(report_);
    if (!display) {
        return false;
    }
    std::unique_ptr<WaylandLink> watched = watch(*display);
    if (!watched) {
        return false;
    }
    display->run = ++*options_.runs;
    lucent::info("stage", "the stage is up: DISPLAY={} WAYLAND_DISPLAY={} LIBEI_SOCKET={}",
                 display->x11Display, display->waylandDisplay, display->eiSocket);
    const std::scoped_lock lock{mutex_};
    display_ = std::move(display);
    watched_ = std::move(watched);
    reported_.notify_all();
    return true;
}

bool GameStage::runOnce(const std::stop_token& stop) {
    std::error_code ec;
    fs::remove(report_, ec);
    const fs::path log =
        options_.logDir / (options_.name.empty() ? std::string{"gamescope-stage.log"}
                                                 : "gamescope-stage-" + options_.name + ".log");
    if (!std::ofstream{log, std::ios::trunc}) {
        lucent::error("stage", "cannot write the stage's log {}", log.string());
        return false;
    }
    const fs::path self = ownExecutable();
    if (self.empty()) {
        return false;
    }
    launch::ProcessLauncher stage{options_.containment};
    std::string failure;
    if (!stage.start(stageName(options_) + ".scope", options_.gamescope.string(),
                     stageArgs(options_.output, self.string(), report_), failure, {}, {}, log)) {
        lucent::error("stage", "cannot start the stage: {}", failure);
        return false;
    }
    lucent::info("stage", "the stage starts at {}x{}, its output in {}", options_.output.width,
                 options_.output.height, log.string());
    bool reported = false;
    // The stage is its Gamescope: the keeper can outlive one that crashed.
    while (!stop.stop_requested() && stage.startedRunning()) {
        reported = reported || takeReport();
        std::unique_lock lock{mutex_};
        wake_.wait_for(lock, stop, poll, [] {
            return false;
        });
    }
    {
        const std::scoped_lock lock{mutex_};
        display_.reset();
        watched_.reset();
    }
    stage.stop();
    fs::remove(report_, ec);
    lucent::info("stage", "the stage ended (status {})", stage.exitStatus());
    return true;
}

} // namespace opensu::session
