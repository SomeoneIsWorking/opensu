// browser_pad — the pad driving openSU's browser while it is open, played into the stage
// (`stream::ScreenInput`) as a mouse and keys: the d-pad and the left stick move the pointer,
// faster the longer they are held, A clicks and X right-clicks (a picture's menu has Use as cover),
// B goes back a page, L1 and R1 are Page Up and Page Down. Start closing the browser is the
// shell's.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <vector>

#include "display/game_display.hpp"
#include "gamepad/event.hpp"
#include "stream/screen_input.hpp"
#include "stream/stream_wire.hpp"

namespace opensu::app {

class BrowserPad {
  public:
    using Clock = std::chrono::steady_clock;

    /// The keys (USB usages) `button` holds; none for a button that is not a key.
    [[nodiscard]] static std::vector<std::uint8_t> keysOf(gamepad::Button button);
    /// The pointer's speed, in shares of the screen a second, once a direction has been held for
    /// `held`.
    [[nodiscard]] static double pointerSpeed(Clock::duration held);

    /// Opens the stage's keyboard and pointer, the pointer in the middle; throws
    /// std::runtime_error when it cannot.
    explicit BrowserPad(const display::GameDisplaySource& stage);

    /// Presses or lets go of `event`'s button at `now`.
    void button(const gamepad::Event& event, Clock::time_point now);
    /// Once a frame: moves the pointer by the directions held since the last call.
    void follow(Clock::time_point now);
    /// Lets go of every key and button held.
    void release();
    /// Where the pad's pointer is, across and down the stage from 0 to 1, once the pad has
    /// steered or clicked since the window's own pointer last moved; nothing before.
    [[nodiscard]] std::optional<std::pair<float, float>> pointer() const;
    /// The window's own pointer moved, so the pad's is no longer where the stage's is.
    void yield() noexcept {
        steered_ = false;
    }

  private:
    void sendKeys();

    stream::ScreenInput screen_;
    std::vector<gamepad::Button> held_;
    stream::wire::MouseState mouse_;
    /// Where the pointer is, in `MouseState` units, between whole steps.
    double x_;
    double y_;
    /// When the directions held now started being held, and when the pointer last moved.
    Clock::time_point since_;
    Clock::time_point moved_;
    bool steered_{false};
};

} // namespace opensu::app
