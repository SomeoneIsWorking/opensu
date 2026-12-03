// shell_session — the session Painted Wall's shell runs in and what it offers: its own compositor
// started around the shell, the windows a launched game shows, the focus, and Steam's own windows
// kept out of sight. One backend per OS, picked in CMakeLists.txt: Gamescope on Linux
// (`shell_session_gamescope.cpp`, the only user of `src/session`); the Windows or macOS desktop,
// whose windows tell when a game shows (`shell_session_desktop.cpp`); Android's Activity tasks
// (`shell_session_android.cpp`).
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "config/arguments.hpp"
#include "config/config.hpp"
#include "display/focus.hpp"
#include "display/game_display.hpp"
#include "launch/containment.hpp"
#include "launch/game_windows.hpp"

struct SDL_Window;

namespace paintedwall::app {

class ShellSession {
  public:
    ShellSession() = default;
    ShellSession(const ShellSession&) = delete;
    ShellSession& operator=(const ShellSession&) = delete;
    ShellSession(ShellSession&&) = delete;
    ShellSession& operator=(ShellSession&&) = delete;
    virtual ~ShellSession() = default;

    /// Tells the handoff when a game shows a window; null where the session cannot tell.
    [[nodiscard]] virtual launch::GameWindows* gameWindows() noexcept = 0;
    /// Keeps Painted Wall's own Steam's windows out of sight, or lets them show again.
    virtual void hideSteamWindows(bool hides) = 0;
    /// A reader of the window in focus where games show, the stage's when there is one, for
    /// `FocusFollow`; null where there is none.
    [[nodiscard]] virtual std::unique_ptr<display::FocusSource> focusSource() = 0;
    /// Whether the shell's window covers its monitor: Gamescope composites a window as the overlay
    /// only when it spans the screen.
    [[nodiscard]] virtual bool coversMonitor() const noexcept = 0;
    /// Whether the shell's window can leave the desktop while Painted Wall goes on running: a
    /// desktop window or a Gamescope nested on a desktop, not a session of its own.
    [[nodiscard]] virtual bool hidesWindow() const noexcept = 0;
    /// Takes the shell's window `shell` off the desktop, or puts it back; only where
    /// `hidesWindow`.
    virtual void hideWindow(SDL_Window* shell, bool hidden) = 0;
    /// The stage games run on and show from inside the shell's window; nothing when they run
    /// beside the shell in its own Gamescope.
    [[nodiscard]] virtual std::optional<display::GameDisplay> stageDisplay() const = 0;
};

/// The session the shell runs in: inside Gamescope, its windows and focus; on Windows and macOS,
/// the desktop's windows; on Android, its Activity's task; null outside Gamescope on Linux. Inside
/// Gamescope games run on a stage of the shell's own. Throws std::runtime_error when the display
/// or the stage cannot be opened.
[[nodiscard]] std::unique_ptr<ShellSession> openShellSession(const config::Config& config,
                                                             launch::Containment containment);

/// The Gamescope Painted Wall itself runs in, as the display games show on when they have no stage.
[[nodiscard]] inline display::GameDisplay ownGameDisplay(const config::Config& config) {
    return {.x11Display = config.x11Display,
            .waylandDisplay = config.gamescopeWaylandDisplay,
            .eiSocket = config.eiSocket};
}

/// Runs Painted Wall inside a compositor of its own when this OS has one: the run's exit status.
/// Nothing when the shell is to run here as it is.
[[nodiscard]] std::optional<int> runInOwnSession(const config::Config& config,
                                                 const config::Arguments& arguments,
                                                 const std::vector<std::string>& args);

/// `--stage-keeper REPORT`: the stage's own child, which reports the display it runs on to `report`
/// and waits; the run's exit status. 1 where this OS has no stage.
[[nodiscard]] int runStageKeeper(const config::Config& config, const std::string& report);

/// What `--help` says of this OS's session, each part whole help lines: the plain run, what a
/// hidden run leaves out, where `--sound` plays, the options and environment only it has.
struct SessionHelp {
    std::string_view run;
    std::string_view hidden;
    std::string_view sound;
    std::string_view options;
    std::string_view environment;
};

[[nodiscard]] SessionHelp sessionHelp() noexcept;

} // namespace paintedwall::app
