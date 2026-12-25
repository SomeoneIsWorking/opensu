// game_tint — the interface's palette in the colours of the focused game: once the focus has rested
// on a game the palette fades to its colours, and to the theme's own on anything that is no game.
#pragma once

#include <chrono>
#include <optional>

#include "theme/game_colours.hpp"
#include "theme/interface_theme.hpp"

namespace opensu::ui {

class GameTint {
  public:
    using Clock = std::chrono::steady_clock;

    /// How long the focus rests on a game before the palette goes to it, and how long it takes.
    static constexpr std::chrono::milliseconds rest{180};
    static constexpr std::chrono::milliseconds fade{280};

    /// The theme's own palette, and what of it takes the games' colours. The palette is there at
    /// once.
    void setTheme(const theme::Palette& own, theme::GameColourUse use);
    /// The colours of what is focused at `now`; nothing for what has none.
    void follow(const std::optional<theme::GameColours>& game, Clock::time_point now);
    /// Moves the palette on to `now`; true when it changed.
    bool step(Clock::time_point now);
    /// Goes straight to where the palette is headed, for a still frame.
    void settle();

    [[nodiscard]] const theme::Palette& palette() const noexcept {
        return shown_;
    }

  private:
    [[nodiscard]] theme::Palette target() const;

    theme::Palette own_;
    theme::GameColourUse use_{theme::GameColourUse::None};
    /// What is focused, since when, and what the palette is in or going to.
    std::optional<theme::GameColours> wanted_;
    Clock::time_point wantedAt_{};
    std::optional<theme::GameColours> taken_;
    theme::Palette from_;
    theme::Palette to_;
    theme::Palette shown_;
    Clock::time_point began_{};
    bool moving_{false};
};

} // namespace opensu::ui
