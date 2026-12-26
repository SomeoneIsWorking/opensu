// game_overlay — openSU's window composited over a running game, where the platform has such
// an overlay, and the shortcuts pressed while the game has the keyboard. One backend per OS, picked
// in CMakeLists.txt: on Linux the games are on the shell's stage, the window stays in front and
// their shortcuts are its own keys (`game_overlay_gamescope.cpp`); on Windows and macOS the window
// itself, lowered behind the game and raised over it, see-through where the window is translucent
// (`game_overlay_raised_window.cpp`); on Android the shell's translucent Activity brought over the
// runner's, or a game in the shell's window, under its own surface
// (`game_overlay_activity_task.cpp`). On macOS a Wine game's windows are hosted under the shell's
// own interface instead, their pictures shared by the window server and the keyboard and mouse
// forwarded to them through the `EmbedSocket`; a game that does not embed (a native one, or a
// runner without the socket) gets the raised window (`game_overlay_layer_host.mm`). Where none is
// opened (outside the shell's session) `GameScreen` hides and shows the window instead.
#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "display/overlay_mode.hpp"
#include "embed_socket.hpp"
#include "input/shortcuts.hpp"
#include "shell_window.hpp"

namespace opensu::app {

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
    /// Whether the player's input goes to the game without passing the shell's loop, which then
    /// hears of what is its own as an event.
    [[nodiscard]] virtual bool gameKeepsInput() const {
        return false;
    }
    /// A game is running: the window becomes the overlay, showing nothing.
    virtual void enter() = 0;
    /// Shows or hides the overlay, with the keyboard only when `Interactive`.
    virtual void show(display::OverlayMode mode) = 0;
    /// The game's windows are gone: the window is an ordinary app again and takes focus back.
    virtual void leave() = 0;
    /// Where a touch over the game that starts there comes to the window, in pixels: within `edge`
    /// of the left edge, and on the on-screen keyboard while it types into the game, from `left`,
    /// `top` to `right`, `bottom`.
    struct ShellTouches {
        int edge{0};
        int left{0};
        int top{0};
        int right{0};
        int bottom{0};

        bool operator==(const ShellTouches&) const = default;
    };
    /// Whether the game's text field that asked for the keyboard since the last call is in the
    /// screen's lower half; nothing when none did.
    [[nodiscard]] virtual std::optional<bool> textIsLow() {
        return std::nullopt;
    }
    /// Nothing where the window gets them already.
    virtual void shellTouches(const ShellTouches& /*touches*/) {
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
    /// Waits until `until` where the game's input passes through the shell, handing it on as it
    /// comes; `take` takes the waiting events and says whether one is the shell's own, which ends
    /// the wait. False, at once, where it does not.
    [[nodiscard]] virtual bool awaitInput(std::chrono::steady_clock::time_point /*until*/,
                                          const std::function<bool()>& /*take*/) {
        return false;
    }
};

/// Whether a built-in core's game can draw inside the shell's window here (`RunnerRelay`).
[[nodiscard]] bool embedsGames() noexcept;

/// Whether the Windows game in the shell's window shows a picture of its own now, from any thread;
/// empty where Wine games are shown by the display.
[[nodiscard]] std::function<bool()> windowsGamePicture();
/// Where that game's log goes, empty where the launch keeps it.
[[nodiscard]] std::filesystem::path windowsGameLog();

/// The overlay over `window`, or null where the platform has none; a game it embeds talks to it
/// through `embed`. On Linux games run on the shell's stage and show inside `window`. Throws
/// std::runtime_error when the platform has one that cannot be opened.
[[nodiscard]] std::unique_ptr<GameOverlay> openGameOverlay(ShellWindow& window, EmbedSocket& embed);

} // namespace opensu::app
