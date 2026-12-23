// unlock_notice — the achievements unlocked while a game is played, shown over it one after
// another: each held a few seconds, then faded out before the next.
#pragma once

#include <chrono>
#include <deque>
#include <filesystem>
#include <string>

#include "panel_fade.hpp"

namespace opensu::ui {

/// How long each stays up.
inline constexpr std::chrono::milliseconds unlockNoticeHold{5000};
inline constexpr FadeSpec unlockNoticeFade{110.0f, 260.0f, 0.96f, 140.0f, 0.985f};

struct Unlock {
    std::string title;
    std::string text;
    /// Its picture; empty while there is none.
    std::filesystem::path picture;

    bool operator==(const Unlock&) const = default;
};

class UnlockNotice {
  public:
    using Clock = std::chrono::steady_clock;

    /// Shows `unlock` after those already waiting.
    void add(Unlock unlock);
    /// Moves on to the next once one's time is over.
    void tick(Clock::time_point now);
    /// Drops what is shown and waiting: the game ended.
    void clear();

    /// The one drawn; meaningful while `visible`.
    [[nodiscard]] const Unlock& shown() const noexcept {
        return shown_;
    }
    [[nodiscard]] PanelLook look(Clock::time_point now) const noexcept {
        return fade_.look(now);
    }
    /// Whether anything is drawn or waits to be.
    [[nodiscard]] bool visible(Clock::time_point now) const noexcept {
        return !waiting_.empty() || fade_.visible(now);
    }

  private:
    PanelFade fade_{unlockNoticeFade};
    Unlock shown_;
    std::deque<Unlock> waiting_;
    Clock::time_point shownAt_{};
    bool holding_{false};
};

} // namespace opensu::ui
