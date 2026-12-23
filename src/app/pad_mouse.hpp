// pad_mouse — the pads as the mouse of the game in front, by its mapping: the gyro while its button
// is held (`input::GyroPointer`), the sticks that are the mouse (`input::stickPush`) and the
// buttons and chords that click or turn the wheel. Motion is relative while the game hides its cursor, as one that
// locks the mouse does; while it shows one, a stick points across the stage's picture instead and
// `pointer` says where, for the shell to draw, since the picture holds no cursor. A button that is
// part of a chord does only what the chord does. Everything held is let go when the game loses the
// controls. Main loop only.
#pragma once

#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "game_mouse.hpp"
#include "gamepad/event.hpp"
#include "gamepad/motion_turn.hpp"
#include "gamepad/pad_translator.hpp"
#include "gpu2d/gpu_window.hpp"
#include "input/button_map.hpp"
#include "input/chord_set.hpp"
#include "input/gyro_pointer.hpp"
#include "input/mouse_nudge.hpp"
#include "input/pad_chords.hpp"
#include "input/stick_pointer.hpp"

namespace opensu::app {

class PadMouse {
  public:
    using Clock = input::PadChords::Clock;

    /// A stick's full tilt at 100 percent: counts a second to a game that hides its cursor, and
    /// picture heights a second across one that shows it.
    static constexpr double countsPerSecond = 1200.0;
    static constexpr double heightsPerSecond = 1.0;

    /// Where the pads stand this frame.
    struct Pads {
        std::map<std::string, gamepad::Turn> turns;
        std::map<std::string, gamepad::PadAxes> axes;
    };

    /// `chords` are the ones in force; `open` opens the game's mouse the first time it is needed,
    /// throwing std::runtime_error when it cannot.
    PadMouse(const input::ChordSet& chords, std::function<std::unique_ptr<GameMouse>()> open);

    /// The game in front plays with `map`; what `map` no longer holds is let go.
    void play(const input::ButtonMap& map);
    /// No game is in front: nothing is the mouse, which closes.
    void end();
    /// Whether anything of the mapping is the mouse, or a click it had is still to be let go of.
    [[nodiscard]] bool bound() const noexcept {
        return gyro_.bound() || !sticks_.empty() || !clicks_.empty() || !chordClicks_.empty() ||
               !waiting_.empty() || !down_.empty();
    }
    /// Follows the pads' presses and releases, all heard at `at`.
    void feed(const std::vector<gamepad::Event>& events, Clock::time_point at);
    /// Once a frame after `feed`: moves and clicks the mouse of a game over a picture of `picture`
    /// pixels, while the game has the controls.
    void follow(bool controls, const Pads& pads, gpu2d::PixelSize picture, Clock::time_point at);
    /// Where a stick points over the picture, across and down from 0 to 1; nothing while no stick
    /// has pointed since the window's own pointer last moved.
    [[nodiscard]] std::optional<std::pair<float, float>> pointer() const;
    /// The window's own pointer moved to `x`, `y` across the picture: a stick goes on from there.
    void yield(double x, double y);

  private:
    /// A click to send.
    struct Click {
        input::MouseButton button{input::MouseButton::Left};
        bool down{false};
    };

    void press(const std::string& pad, gamepad::Button button);
    /// `chord` was played: its click is held until its trigger is let go.
    void play(const std::string& pad, const input::PadChord& chord);
    void hold(const std::string& pad, gamepad::Button button, input::MouseButton click);
    void release(const std::string& pad, gamepad::Button button);
    /// Whether any pad's button holds `button`.
    [[nodiscard]] bool holds(input::MouseButton button) const;
    /// Lets go of everything held, in the game too.
    void letGo();
    /// Opens the mouse; false once it was refused in this game.
    bool open();
    /// Moves the mouse by the gyro's `nudge` and `seconds` of the sticks' `push`.
    void move(const input::MouseNudge& nudge, const input::StickPush& push, double seconds,
              gpu2d::PixelSize picture);

    std::function<std::unique_ptr<GameMouse>()> open_;
    std::unique_ptr<GameMouse> mouse_;
    bool refused_{false};
    const input::ChordSet& inForce_;
    input::PadChords chords_;
    input::GyroPointer gyro_;
    std::map<gamepad::Stick, input::StickMouse> sticks_;
    std::map<gamepad::Button, input::MouseButton> clicks_;
    std::map<input::PadChord, input::MouseButton> chordClicks_;
    /// Whether the game had the controls last frame; only then does a press click.
    bool controls_{false};
    /// The mouse button each pad's held button presses.
    std::map<std::pair<std::string, gamepad::Button>, input::MouseButton> held_;
    /// Clicks not yet sent, one a frame, so a tap let out whole is seen going down.
    std::deque<Click> waiting_;
    /// The mouse buttons down in the game.
    std::set<input::MouseButton> down_;
    input::NudgeSum counts_;
    /// Where a stick points across the picture, and whether it does.
    double x_{0.5};
    double y_{0.5};
    bool pointing_{false};
    std::optional<Clock::time_point> followed_;
};

} // namespace opensu::app
