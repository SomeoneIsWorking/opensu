// gamescope_windows — the windows Gamescope would show, whose processes own them, and which one
// it has focused (`window_focus`).
//
// The fork's gamescope_windows Wayland protocol, on the stage's own socket, sends the focusable
// windows as (window, app id, pid) triples, Xwayland or xdg (an xdg id has the top bit set), the
// pid found by Gamescope itself, each one's title, the focused window, its size, and whether the
// cursor shown has no visible pixel; each on bind and on every change.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "launch/game_windows.hpp"
#include "reconnecting.hpp"
#include "window_focus.hpp"

namespace opensu::session {

class GamescopeWindows final : public launch::GameWindows, public display::FocusSource {
  public:
    /// Opens its own connection to the Gamescope `display`, for the thread that asks, and again
    /// after the stage restarts. Throws std::runtime_error when it cannot be opened or offers no
    /// gamescope_windows.
    explicit GamescopeWindows(const display::GameDisplaySource& display);
    ~GamescopeWindows() override;

    GamescopeWindows(const GamescopeWindows&) = delete;
    GamescopeWindows& operator=(const GamescopeWindows&) = delete;

    [[nodiscard]] bool anyOwnedBy(const std::vector<launch::ProcessId>& pids) override;

    /// The windows Gamescope could focus now, in the order it prefers them; good until the next
    /// call.
    [[nodiscard]] const std::vector<FocusableWindow>& focusable();
    /// The window it has focused, 0 for none.
    [[nodiscard]] std::uint64_t focused();
    /// The title of one of the `focusable` windows in UTF-8; empty when it has none.
    [[nodiscard]] std::string titleOf(std::uint64_t window);

    /// The first call answers with the focus as it is; later calls only when it or the list
    /// changed.
    [[nodiscard]] std::optional<display::FocusedWindow> takeChange() override;

    /// The focused window's width and height, 0 by 0 when Gamescope focuses none.
    [[nodiscard]] std::pair<std::uint32_t, std::uint32_t> focusedSize();
    /// Whether the cursor shown has no visible pixel, as when a game locks the mouse.
    [[nodiscard]] bool cursorEmpty();

  private:
    struct Connection;
    Reconnecting<Connection> connection_;
    bool reported_{false};
};

} // namespace opensu::session
