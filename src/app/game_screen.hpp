// game_screen — how Painted Wall's window relates to a running game. Inside Gamescope the window is
// the overlay over the game: interactive while a menu or page is up, which takes the keyboard and
// rests the game's pads, passive while the chord list is up, which leaves both to the game (the
// shell still hears every pad edge, so chords play), and typing while the on-screen keyboard is up
// over it, which rests the pads and leaves the game the keyboard it is typed into. Elsewhere the
// window is hidden while the game runs and shown only for a menu or page; mapping it would take the
// focus, so it stays hidden for a passive overlay. One owner of the window flag, the overlay
// (`GameOverlay`, which also watches the game-time keys) and the pads' block.
#pragma once

#include <functional>
#include <memory>
#include <utility>

#include "display/overlay_mode.hpp"
#include "game_overlay.hpp"
#include "shell_window.hpp"

namespace paintedwall::app {

class GameScreen {
  public:
    /// `hidden` is a maintainer run, whose window is never mapped. `blockPads` rests the game's
    /// pads (true) or gives them back (false).
    GameScreen(bool hidden, std::function<void(bool blocked)> blockPads)
        : hidden_{hidden}, blockPads_{std::move(blockPads)} {
    }

    /// The window it shows and hides, once it is open.
    void attach(ShellWindow& window) noexcept {
        window_ = &window;
    }
    /// Inside the shell's session: the attached window becomes the overlay and keys are watched
    /// in-game, where the platform has the overlay (`openGameOverlay`); a game it embeds talks to
    /// it through `embed`. With `hostsGames` the games show inside the window (`openGameOverlay`).
    void attachOverlay(EmbedSocket& embed, bool hostsGames);

    /// A game started or ended. The window and the overlay follow; nothing is shown.
    void setRunning(bool running);
    [[nodiscard]] bool running() const noexcept {
        return running_;
    }
    /// The game is being closed: the overlay stays up until it has gone, for on Android bringing
    /// the game forward lets the system stop the shell that has to see it end.
    void closing() noexcept {
        closing_ = true;
    }
    /// What is wanted over the running game: `Interactive` for a menu or page, `Passive` for the
    /// chord list, `Typing` for the keyboard. Applied once per change.
    void show(display::OverlayMode wanted);
    [[nodiscard]] display::OverlayMode mode() const noexcept {
        return mode_;
    }
    /// Inside Gamescope with no game running: puts the window back in front of whatever another
    /// program mapped since. Gamescope focuses the most recently mapped window (steamcompmgr.cpp
    /// is_focus_priority_greater), so the window is mapped again.
    void takeFocus();

    /// The overlay, which watches the game-time keys; null outside Gamescope.
    [[nodiscard]] GameOverlay* overlay() noexcept {
        return overlay_.get();
    }

  private:
    /// Shows or hides the attached window, which a hidden run never maps.
    void showWindow(bool shown);

    bool hidden_;
    bool running_{false};
    bool closing_{false};
    std::function<void(bool blocked)> blockPads_;
    ShellWindow* window_{};
    display::OverlayMode mode_{display::OverlayMode::Hidden};
    std::unique_ptr<GameOverlay> overlay_;
};

} // namespace paintedwall::app
