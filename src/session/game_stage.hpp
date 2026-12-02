// session — the stage: a headless Gamescope of Painted Wall's that games, Steam and emulators run
// in while Painted Wall's window shows their picture (docs/plans/painted-wall-hosts-game-view.md).
#pragma once

#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>

#include "display/output.hpp"
#include "launch/containment.hpp"
#include "restart_budget.hpp"

namespace paintedwall::session {

/// Where a program on the stage shows and is driven: its Xwayland, its Wayland socket (which
/// Gamescope also names in WAYLAND_DISPLAY) and its libei socket.
struct StageDisplay {
    std::string x11Display;
    std::string waylandDisplay;
    std::string eiSocket;

    bool operator==(const StageDisplay&) const = default;
};

/// Writes `display` to `report` whole, for the stage to read.
[[nodiscard]] bool writeStageReport(const std::filesystem::path& report,
                                    const StageDisplay& display);

/// The display a keeper wrote to `report`; nothing until it is there whole.
[[nodiscard]] std::optional<StageDisplay> readStageReport(const std::filesystem::path& report);

/// The stage's own child: writes the display it was started on to `report` and waits for the
/// stage to end it. Returns 1 when the report cannot be written.
[[nodiscard]] int runStageKeeper(const std::filesystem::path& report, const StageDisplay& display);

class GameStage {
  public:
    struct Options {
        /// Names its scope, `<session>-stage.scope`.
        std::string session;
        /// The pinned fork's binary (`Config::gamescope`).
        std::filesystem::path gamescope;
        /// Holds `gamescope-stage.log`.
        std::filesystem::path logDir;
        /// Holds the keeper's report.
        std::filesystem::path runtimeDir;
        launch::Containment containment;
        /// The stage's size and rate: the shell's display.
        display::Output output;
        RestartLimit restarts;
    };

    /// Starts the stage and keeps it up, restarting a crashed one within `restarts`.
    explicit GameStage(Options options);
    GameStage(const GameStage&) = delete;
    GameStage& operator=(const GameStage&) = delete;
    GameStage(GameStage&&) = delete;
    GameStage& operator=(GameStage&&) = delete;
    ~GameStage() = default;

    /// The stage's display once its keeper has reported it; nothing while it starts or is down.
    [[nodiscard]] std::optional<StageDisplay> display() const;

  private:
    void keep(const std::stop_token& stop);
    /// Runs one Gamescope until it ends or `stop`; false when it could not start.
    bool runOnce(const std::stop_token& stop);

    Options options_;
    std::filesystem::path report_;
    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    std::optional<StageDisplay> display_;
    /// Last, so it stops the stage and everything in it before the rest goes.
    std::jthread keeper_;
};

} // namespace paintedwall::session
