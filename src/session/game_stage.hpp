// session — the stage: a headless Gamescope of openSU's that games, Steam and emulators run
// in while openSU's window shows their picture (docs/plans/opensu-hosts-game-view.md).
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>

#include "display/game_display.hpp"
#include "display/output.hpp"
#include "launch/containment.hpp"
#include "launch/process_id.hpp"
#include "restart_budget.hpp"
#include "wayland_link.hpp"

namespace opensu::session {

using display::GameDisplay;

/// Writes `display` to `report` whole, for the stage to read.
[[nodiscard]] bool writeStageReport(const std::filesystem::path& report,
                                    const GameDisplay& display);

/// The display a keeper wrote to `report`; nothing until it is there whole.
[[nodiscard]] std::optional<GameDisplay> readStageReport(const std::filesystem::path& report);

/// The stage's own child: writes the display it was started on to `report` and waits for the
/// stage to end it, or returns once the openSU of process `owner` has ended, which ends the stage.
/// Returns 1 when the report cannot be written.
[[nodiscard]] int runStageKeeper(const std::filesystem::path& report, const GameDisplay& display,
                                 launch::ProcessId owner);

/// Removes the stage reports in `runtimeDir` an openSU that died left behind
/// (`launch::OrphanedScopes::leftBehind`), as a new stage starts; how many it removed.
int removeLeftReports(const std::filesystem::path& runtimeDir);

class GameStage {
  public:
    struct Options {
        /// Names its scope, `<session>-stage.scope`.
        std::string session;
        /// Tells a game's own stage from the shared one: `<session>-stage-<name>.scope`, and so its
        /// report and log. Empty for the shared one.
        std::string name{};
        /// Counts the runs of every stage sharing it, so no two have the same `GameDisplay::run`.
        std::shared_ptr<std::atomic<unsigned>> runs{std::make_shared<std::atomic<unsigned>>(0)};
        /// The pinned fork's binary (`Config::gamescope`).
        std::filesystem::path gamescope;
        /// Holds `gamescope-stage.log`, `gamescope-stage-<name>.log`.
        std::filesystem::path logDir;
        /// Holds the keeper's report.
        std::filesystem::path runtimeDir;
        launch::Containment containment;
        /// The size and rate it starts at: the shell's display then. `app::GamePresentation` gives
        /// it the display's later ones, to a stage that came back too.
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
    /// Nothing either from the moment its Gamescope lets go of its connections, which is before
    /// another could take its names and some time before it has ended.
    [[nodiscard]] std::optional<GameDisplay> display() const;

    /// `display()` for whoever connects to the stage or starts a program on it. Outlived by this.
    [[nodiscard]] display::GameDisplaySource source() const;

    /// The stage's display once its keeper has reported it, waiting at most `wait`; nothing at once
    /// when the stage kept ending and is not started again.
    [[nodiscard]] std::optional<GameDisplay> waitForDisplay(std::chrono::milliseconds wait);

    /// Whether it ended and is not started again.
    [[nodiscard]] bool gaveUp() const;

  private:
    void keep(const std::stop_token& stop);
    /// Runs one Gamescope until it ends or `stop`; false when it could not start.
    bool runOnce(const std::stop_token& stop);
    /// Takes the display the keeper reported and watches it; false until it is there.
    bool takeReport();

    Options options_;
    std::filesystem::path report_;
    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    std::condition_variable reported_;
    std::optional<GameDisplay> display_;
    /// A connection to the stage that is only watched for its end; set with `display_`.
    std::unique_ptr<WaylandLink> watched_;
    /// The keeper starts it no more.
    bool gaveUp_{false};
    /// Last, so it stops the stage and everything in it before the rest goes.
    std::jthread keeper_;
};

} // namespace opensu::session
