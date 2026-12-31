// idle_game — a game played on this device that nobody has touched for a while (plan 667): a minute
// before its time is over a question over the game asks whether anyone still plays, which any press
// answers without reaching the game; unanswered, the game is suspended. Main loop only.
#pragma once

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"

namespace opensu::app {

class IdleGame {
  public:
    using Clock = std::chrono::steady_clock;

    struct Pass {
        /// The game in front, played on this device and able to wait; empty for none.
        std::string gameId;
        std::string title;
        /// How long it may be left alone; zero is for ever.
        std::chrono::minutes limit{0};
        /// A pad, a key, the mouse or a finger did something.
        bool touched{false};
        /// When a guest in the game last played.
        std::optional<Clock::time_point> guest{};
    };

    /// `suspend` suspends the game with that id; false when it cannot be now.
    IdleGame(gpu2d::ui::Navigator& navigator, audio::SdlSoundPlayer& sounds,
             std::function<bool(const std::string& id)> suspend)
        : navigator_{navigator}, sounds_{sounds}, suspend_{std::move(suspend)} {
    }

    void follow(const Pass& pass, Clock::time_point now);

  private:
    void ask(const Pass& pass);
    void close();

    gpu2d::ui::Navigator& navigator_;
    audio::SdlSoundPlayer& sounds_;
    std::function<bool(const std::string& id)> suspend_;
    std::string gameId_;
    Clock::time_point played_{};
    /// The question's title while it is up.
    std::string title_;
    /// Keep playing was picked.
    bool answered_{false};
};

} // namespace opensu::app
