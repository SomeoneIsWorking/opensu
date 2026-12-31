// notice — what is told in a card over a game or the interface, one after another: an achievement
// unlocked, a friend's message. Each is held for its time, then faded out before the next.
#pragma once

#include <chrono>
#include <deque>
#include <filesystem>
#include <string>
#include <string_view>

#include "icon_catalogue.hpp"
#include "panel_fade.hpp"

namespace opensu::ui {

/// How long each stays up unless it says otherwise.
inline constexpr std::chrono::milliseconds noticeHold{5000};
inline constexpr FadeSpec noticeFade{110.0f, 260.0f, 0.96f, 140.0f, 0.985f};

struct Notice {
    /// What kind of news it is, over the title.
    std::string heading{};
    std::string title{};
    std::string text{};
    /// Its picture; empty while there is none.
    std::filesystem::path picture{};
    /// Drawn where there is no picture.
    Icon icon{Icon::FolderTrophy};
    /// What it is about: a later one about the same takes its place. Empty for none.
    std::string subject{};
    std::chrono::milliseconds hold{noticeHold};

    bool operator==(const Notice&) const = default;
};

class Notices {
  public:
    using Clock = std::chrono::steady_clock;

    /// Shows `notice` after those already waiting, or in place of the one about the same subject.
    void add(Notice notice);
    /// Moves on to the next once one's time is over.
    void tick(Clock::time_point now);
    /// Takes away what is shown or waiting about `subject`.
    void drop(std::string_view subject);

    /// The one drawn; meaningful while `visible`.
    [[nodiscard]] const Notice& shown() const noexcept {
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
    PanelFade fade_{noticeFade};
    Notice shown_;
    std::deque<Notice> waiting_;
    Clock::time_point shownAt_{};
    bool holding_{false};
    /// What is shown is held anew, or its time is over.
    bool again_{false};
    bool over_{false};
};

} // namespace opensu::ui
