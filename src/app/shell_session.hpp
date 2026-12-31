// shell_session — the session openSU's shell runs in and what it offers: its own compositor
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
#include "display/output.hpp"
#include "launch/containment.hpp"
#include "launch/game_places.hpp"
#include "launch/game_windows.hpp"

struct SDL_Window;

namespace opensu::app {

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
    /// Keeps openSU's own Steam's windows out of sight, or lets them show again.
    virtual void hideSteamWindows(bool hides) = 0;
    /// Gives a stage that came back what the last one was told; each turn of the loop.
    virtual void service() = 0;
    /// A reader of the window in focus where games show, the stage's when there is one, for
    /// `FocusFollow`; null where there is none.
    [[nodiscard]] virtual std::unique_ptr<display::FocusSource> focusSource() = 0;
    /// Whether the shell's window covers its monitor, fullscreen, as a console's screen does: on
    /// Linux, where games show inside it.
    [[nodiscard]] virtual bool coversMonitor() const noexcept = 0;
    /// Whether the shell's window can leave the desktop while openSU goes on running: a
    /// desktop window, not a session of its own.
    [[nodiscard]] virtual bool hidesWindow() const noexcept = 0;
    /// Whether a Windows game shows on the desktop without an X display, as macOS's Wine does.
    [[nodiscard]] virtual bool showsWineItself() const noexcept {
        return false;
    }
    /// Whether the system shows a window put away again itself, as macOS's Dock does.
    [[nodiscard]] virtual bool bringsWindowBack() const noexcept {
        return false;
    }
    /// Takes the shell's window `shell` off the desktop, or puts it back; only where
    /// `hidesWindow`.
    virtual void hideWindow(SDL_Window* shell, bool hidden) = 0;
    /// Displays of their own for the games that take one; null where games share the session's.
    [[nodiscard]] virtual launch::GamePlaces* gamePlaces() noexcept {
        return nullptr;
    }
    /// Shows the game `id` where it has a display of its own, the shared one when empty.
    virtual void showGame(const std::string& /*id*/) {
    }
    /// The screen that a game's own display starts at from now on.
    virtual void startGamesAt(const display::Output& /*output*/) {
    }
    /// The stage that Steam and the games sharing a session run on; nothing where `stageDisplay`
    /// is. Outlived by this.
    [[nodiscard]] virtual std::optional<display::GameDisplaySource> sharedStage() const {
        return stageDisplay();
    }
    /// The stage of the game in front, shown inside the shell's window; nothing when games run
    /// beside the shell in its own Gamescope. Outlived by this.
    [[nodiscard]] virtual std::optional<display::GameDisplaySource> stageDisplay() const = 0;
};

/// The session the shell runs in: on Linux the stage games run on, the shell a window on the
/// desktop or in the login session's Gamescope; on Windows and macOS, the desktop's windows; on
/// Android, its Activity's task. Null for a run `without` one on Linux. Throws std::runtime_error
/// when the display or the stage cannot be opened.
[[nodiscard]] std::unique_ptr<ShellSession>
openShellSession(const config::Config& config, launch::Containment containment, bool without);

/// The Gamescope openSU itself runs in, as the display games show on when they have no stage.
[[nodiscard]] inline display::GameDisplay ownGameDisplay(const config::Config& config) {
    return {.x11Display = config.x11Display,
            .waylandDisplay = config.gamescopeWaylandDisplay,
            .eiSocket = config.eiSocket};
}

/// Runs a login session's compositor with openSU inside it (Gamescope on the seat, on Linux):
/// the run's exit status. Nothing when the shell is to run here as it is, on a desktop.
[[nodiscard]] std::optional<int> runInOwnSession(const config::Config& config,
                                                 const config::Arguments& arguments,
                                                 const std::vector<std::string>& args);

/// `--stage-keeper REPORT PID`: the stage's own child, which reports the display it runs on to
/// the report and waits while its openSU runs; the run's exit status. 1 where this OS has no stage.
[[nodiscard]] int runStageKeeper(const config::Config& config, const config::StageKeeper& keeper);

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

} // namespace opensu::app
