// gamescope_windows — the windows Gamescope would show, whose processes own them, and which one
// it has focused (`window_focus`).
//
// Gamescope publishes GAMESCOPE_FOCUSABLE_WINDOWS on the root window: one (window, app id, pid)
// triple per window it could focus, Xwayland or xdg (the fork gives xdg windows ids with the top
// bit set), the pid found by Gamescope itself, so a window that names no _NET_WM_PID still
// counts. GAMESCOPE_FOCUSED_WINDOW names the focused one in every mode.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "launch/game_windows.hpp"
#include "window_focus.hpp"
#include "x_reconnecting.hpp"

namespace paintedwall::session {

class GamescopeWindows final : public launch::GameWindows, public display::FocusSource {
  public:
    /// Opens its own connection to the X display `display`, for the thread that asks, and again
    /// after the stage restarts. Throws std::runtime_error when the display cannot be opened.
    explicit GamescopeWindows(const std::string& display);
    ~GamescopeWindows() override;

    GamescopeWindows(const GamescopeWindows&) = delete;
    GamescopeWindows& operator=(const GamescopeWindows&) = delete;

    [[nodiscard]] bool anyOwnedBy(const std::vector<launch::ProcessId>& pids) override;

    /// The pids owning a focusable window now.
    [[nodiscard]] std::vector<launch::ProcessId> owners();

    /// The first call starts watching the root for focus changes; later calls answer only when
    /// one of the two properties changed.
    [[nodiscard]] std::optional<display::FocusedWindow> takeChange() override;

  private:
    [[nodiscard]] std::vector<FocusableWindow> focusable();
    [[nodiscard]] display::FocusedWindow focused();

    struct Connection;
    XReconnecting<Connection> connection_;
};

} // namespace paintedwall::session
