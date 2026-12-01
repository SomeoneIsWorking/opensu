// session — runs paintedwall inside its own Gamescope.
//
// On a desktop there is no compositor of Painted Wall's own, so it makes one: a nested
// Gamescope at the monitor's size, with paintedwall as its client. As a login session it is the
// top-level Gamescope on the seat at the native mode. Steam and every game then run inside
// it, and everything of the session ends when Gamescope does.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <signal.h>

#include "gamescope.hpp"
#include "host/desktop_request.hpp"
#include "launch/containment.hpp"
#include "restart_budget.hpp"

namespace paintedwall::session {

/// The environment variable that tells the inner paintedwall which session it belongs to.
inline constexpr const char* sessionVariable = "PAINTEDWALL_SESSION";

/// The log of a Gamescope for `output` in `logDir`: `gamescope-session.log` for the top-level
/// one, `gamescope-nested.log` for a nested one, so a desktop run keeps the last session's.
[[nodiscard]] std::filesystem::path logOf(const std::filesystem::path& logDir,
                                          const display::Output& output);

class CompositorSession {
  public:
    /// `session` names every scope of the run; `gamescope` is the pinned fork's binary
    /// (`Config::gamescope`); Gamescope's output goes to a log in `logDir` (`Config::stateDir`);
    /// `containment` holds it (`launch::chooseContainment`);
    /// `desktopRequest` is the note Switch to desktop leaves before it stops Gamescope;
    /// `restarts` bounds how often a crashed Gamescope is started again; `desktopWayland` is the
    /// desktop's Wayland socket (`Config::desktopWaylandDisplay`), handed to the Painted Wall
    /// inside.
    CompositorSession(std::string session, std::filesystem::path gamescope,
                      std::filesystem::path logDir, launch::Containment containment,
                      host::DesktopRequest desktopRequest, std::string desktopWayland,
                      RestartLimit restarts = {});

    /// Runs `<this executable> <args>` in a Gamescope sized to `output` (top level when it is
    /// native), in the scope `<session>-compositor.scope`, with the Gamescope WSI layer off
    /// for it (`launch::gamescopeWsiOff`), its stdout and stderr (and so the shell's) in
    /// `logOf(logDir, output)`, emptied at each run and kept across restarts, and waits for it to
    /// end. Then stops
    /// every other scope of the session. When Gamescope ended abnormally (a signal or a non-zero
    /// exit) and nobody asked for the end, a fresh Gamescope is started, within `restarts`.
    /// Returns the last Gamescope's exit status, or 1 when it could not be started, among it a
    /// missing `gamescope`. SIGINT and SIGTERM stop the session instead of killing this process.
    int run(const display::Output& output, const std::vector<std::string>& args);

    /// Whether the last `run` ended because SIGINT or SIGTERM stopped it (a logout or shutdown),
    /// rather than Gamescope ending by itself.
    [[nodiscard]] bool stopRequested() const noexcept {
        return stopRequested_;
    }

  private:
    /// Starts one Gamescope and waits until it has exited or a signal in `signals` stopped it.
    /// Returns its exit status, or -1 when it could not be started.
    int runOnce(const display::Output& output, const std::string& self,
                const std::vector<std::string>& args, const sigset_t& signals);

    /// Whether a Gamescope that ended with `status` is started again; logs the decision.
    bool restartAfter(int status, RestartBudget& budget, const sigset_t& signals);

    /// Stops the scopes of the session that are still up.
    void stopLeftovers() const;

    std::string session_;
    std::filesystem::path gamescope_;
    std::filesystem::path logDir_;
    launch::Containment containment_;
    host::DesktopRequest desktopRequest_;
    std::string desktopWayland_;
    RestartLimit restarts_;
    bool stopRequested_{false};
};

} // namespace paintedwall::session
