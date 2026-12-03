// focus_follow — follows the window Gamescope has focused (`display::FocusSource`) and answers it.
// Painted Wall's own Steam's Big Picture is never wanted (Managed, Isolated): whenever it takes the
// focus, by Guide, a steam:// link or Steam itself, it is closed through the Steam client and the
// shell's window is put back in front. The desktop's Steam (Normal) is never closed. Guide pressed
// while another window is in front of the shell brings the shell back. Without a source (outside
// Gamescope, a hidden run) Painted Wall always holds the focus.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <thread>
#include <vector>

#include "display/focus.hpp"
#include "launch/process_id.hpp"

namespace paintedwall::app {

class FocusFollow {
  public:
    struct Hooks {
        /// The running game's processes.
        std::function<std::vector<launch::ProcessId>()> gamePids;
        /// Asks Steam to leave Big Picture; called on FocusFollow's own thread, one close at a
        /// time, as Steam may be slow.
        std::function<void()> closeBigPicture;
        /// Puts the shell's window in front (`GameScreen::takeFocus`); over a running game it does
        /// nothing, as Gamescope gives the game back the focus once Big Picture is gone.
        std::function<void()> takeFocus;
    };

    explicit FocusFollow(Hooks hooks) : hooks_{std::move(hooks)} {
    }

    /// Starts following `source`; `ownWindow` is Painted Wall's X window. With `stage` the source
    /// is the stage's, which shows only while a game runs or Steam has the pads: otherwise Painted
    /// Wall holds the focus whatever the stage focused, Big Picture still being closed.
    void attach(std::unique_ptr<display::FocusSource> source, std::uint64_t ownWindow, bool stage);
    [[nodiscard]] bool following() const noexcept {
        return source_ != nullptr;
    }
    /// Whether Big Picture taking the focus is closed: only Painted Wall's own Steam's.
    void closeBigPicture(bool closes) noexcept {
        closesBigPicture_ = closes;
    }

    /// Reads a focus change and answers it. `game` is whether a game is launching or running, or
    /// the pads are lent to Steam; its start and end also count as a change.
    void service(bool game);

    [[nodiscard]] display::FocusHolder holder() const noexcept {
        return holder_;
    }
    /// Guide behind another window: puts the shell back in front. On the stage, whose windows the
    /// shell draws itself, Big Picture is closed instead.
    void bringShellBack();
    /// What Guide does now: true when it puts the shell back in front, rather than toggling the
    /// Guide menu. Over a game the menu shows as the overlay whatever is focused.
    [[nodiscard]] bool guideReturns(bool inGame) const noexcept;

  private:
    /// Has the closer call `closeBigPicture` once more, after any close already running; never
    /// waits for one.
    void requestClose();
    void closeOnRequest(const std::stop_token& stop);

    Hooks hooks_;
    std::unique_ptr<display::FocusSource> source_;
    std::uint64_t ownWindow_{};
    bool stage_{false};
    std::optional<display::FocusedWindow> focused_;
    bool game_{false};
    /// Whose window the source has focused.
    display::FocusHolder seen_{display::FocusHolder::PaintedWall};
    display::FocusHolder holder_{display::FocusHolder::PaintedWall};
    bool closesBigPicture_{true};
    std::mutex closeMutex_;
    std::condition_variable_any closeWanted_;
    /// Big Picture took the focus since the closer last began a close.
    bool closePending_{false};
    /// Started on the first close; last, so a close in flight ends before what it uses goes.
    std::jthread closer_;
};

} // namespace paintedwall::app
