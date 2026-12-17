// gyro_pointer — the gyro mouse (docs/plans/gyro-mouse-on-hold.md): while a pad holds a button its
// mapping makes a gyro mouse (`GyroMouse`), how far that pad turned (`gamepad::Turn`, taken report
// by report) moves the mouse: yaw across, pitch up and down, at the button's speed. Turning left or
// tilting the top toward the player moves it left or up, as a camera turns. A part of a count is
// kept for the next move while the button stays held. A pad without motion sensors brings no turn,
// so its button moves nothing. Pure: the shell feeds it the pads' events and turns and sends the
// move to the game's mouse.
#pragma once

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "button_map.hpp"
#include "gamepad/event.hpp"
#include "gamepad/motion_turn.hpp"

namespace opensu::input {

/// Mouse motion in counts, right and down positive.
struct MouseNudge {
    int dx{0};
    int dy{0};

    bool operator==(const MouseNudge&) const = default;
};

/// The counts `turn` moves the mouse at `speed` percent, before rounding.
[[nodiscard]] std::pair<double, double> gyroCounts(const gamepad::Turn& turn, int speed) noexcept;

class GyroPointer {
  public:
    /// The buttons that aim, from the game's mapping (`ButtonMap::gyroMice`); held ones that no
    /// longer aim are let go.
    void bind(std::map<gamepad::Button, GyroMouse> mice);
    /// Whether any button aims.
    [[nodiscard]] bool bound() const noexcept {
        return !mice_.empty();
    }
    /// Follows the pads' presses and releases of the aiming buttons, and pads leaving.
    void feed(const std::vector<gamepad::Event>& events);
    /// The move for each pad's turn since the last call, by `PadInfo::id`, from the pads holding an
    /// aiming button (the fastest one held where a pad holds several).
    [[nodiscard]] MouseNudge move(const std::map<std::string, gamepad::Turn>& turns);
    /// Whether a pad holds an aiming button.
    [[nodiscard]] bool aiming() const noexcept {
        return !held_.empty();
    }
    /// Lets go of every button held, as when the game loses the controls.
    void release() noexcept;

  private:
    std::map<gamepad::Button, GyroMouse> mice_;
    /// The pads and the aiming buttons each holds.
    std::set<std::pair<std::string, gamepad::Button>> held_;
    /// The part of a count not yet sent.
    double restX_{0.0};
    double restY_{0.0};
};

} // namespace opensu::input
