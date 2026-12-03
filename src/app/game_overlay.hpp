// game_overlay — Painted Wall's window composited over a running game, where the platform has such
// an overlay, and the shortcuts pressed while the game has the keyboard. One backend per OS, picked
// in CMakeLists.txt: Gamescope's overlay and XInput2 game keys on Linux, or with the games on the
// shell's stage only the game keys, the window staying in front (`game_overlay_gamescope.cpp`); on
// Windows and macOS the window itself, lowered behind the game and raised over it, see-through
// where the window is translucent
// (`game_overlay_raised_window.cpp`); on Android the shell's translucent Activity brought over the
// runner's, or a hosted game under the shell's own surface (`game_overlay_activity_task.cpp`). On
// macOS a Wine game's windows are hosted under the shell's own interface instead, their pictures
// shared by the window server and the keyboard and mouse forwarded to them through the
// `EmbedSocket`; a game that does not embed (a native one, or a runner without the socket) gets the
// raised window (`game_overlay_layer_host.mm`).
// Where none is opened (outside the shell's session) `GameScreen` hides and shows the window
// instead.
#pragma once

#include <memory>
#include <vector>

#include "display/overlay_mode.hpp"
#include "embed_socket.hpp"
#include "input/shortcuts.hpp"
#include "shell_window.hpp"

namespace paintedwall::app {

class GameOverlay {
  public:
    GameOverlay() = default;
    GameOverlay(const GameOverlay&) = delete;
    GameOverlay& operator=(const GameOverlay&) = delete;
    GameOverlay(GameOverlay&&) = delete;
    GameOverlay& operator=(GameOverlay&&) = delete;
    virtual ~GameOverlay() = default;

    /// Whether the game shows through what the window leaves clear; where it does not, a built-in
    /// game's last frame is drawn behind the menu (`GameBackdrop`).
    [[nodiscard]] virtual bool seesGame() const = 0;
    /// A game is running: the window becomes the overlay, showing nothing.
    virtual void enter() = 0;
    /// Shows or hides the overlay, with the keyboard only when `Interactive`.
    virtual void show(display::OverlayMode mode) = 0;
    /// The game's windows are gone: the window is an ordinary app again and takes focus back.
    virtual void leave() = 0;
    /// Touches that start within `pixels` of the left edge come to the window, over the game too;
    /// nothing where the window gets them already.
    virtual void touchEdge(int /*pixels*/) {
    }
    /// The actions `shortcuts` performs that work with a game up and were pressed since the last
    /// call. Never blocks.
    [[nodiscard]] virtual std::vector<input::Action>
    gameKeys(const input::Shortcuts& shortcuts) = 0;
    /// Whether a Wine game can be shown inside the shell's window, so a launch opens the
    /// `EmbedSocket` for it.
    [[nodiscard]] virtual bool embedsWineGames() const {
        return false;
    }
    /// Follows what an embedded game reported since the last call; each turn of the loop. Never
    /// blocks.
    virtual void service() {
    }
};

/// Whether a built-in core's game can draw inside the shell's window here (`RunnerRelay`).
[[nodiscard]] bool embedsGames() noexcept;

/// The overlay over `window`, or null where the platform has none; a game it embeds talks to it
/// through `embed`. With `hostsGames` games run on the shell's stage and show inside `window`
/// (Linux). Throws std::runtime_error when the platform has one that cannot be opened.
[[nodiscard]] std::unique_ptr<GameOverlay> openGameOverlay(ShellWindow& window, EmbedSocket& embed,
                                                           bool hostsGames);

} // namespace paintedwall::app
