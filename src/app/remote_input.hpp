// remote_input — the player's controls as remote play sends them to the host: the pad's controls
// held, from the shell's own pad events (a real pad and the control channel take one path), the
// first pad's sticks and triggers' travel and, when it has motion sensors, its motion (still while
// a menu has the controls or the pad is gone), the pointer over the picture with the buttons held
// and the wheel's notches, and the keyboard's keys held. Each is sampled once a frame (`state`), so
// a press and its release in one frame are sent held for that frame. Guide and quick settings
// belong to this openSU and are sent for the host's chords alone (`chords`). The game's mapping is
// applied on the host
// (`stream::wire::PadMapping`). The keys and pointer also go to a game on the stage
// (`HostedInput`).
#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "display/letterbox.hpp"
#include "gamepad/event.hpp"
#include "gamepad/motion.hpp"
#include "gamepad/pad_translator.hpp"
#include "input/button_map.hpp"
#include "shell_window.hpp"
#include "stream/stream_wire.hpp"
#include "touch/shooter_keys.hpp"

namespace opensu::app {

class RemoteInput {
  public:
    /// A control the player pressed or let go.
    void button(const gamepad::Event& event);
    /// Hears a frame's presses before this openSU takes its chords out of them, for the chords the
    /// host plays: Guide and quick settings are sent for as long as they are held, and each of
    /// `kept`, chords taken out here that are the game's, from its trigger's press.
    void chords(const std::vector<gamepad::Event>& events, const std::vector<gamepad::Chord>& kept);
    /// The pads' sticks and triggers; the first pad's stand for the player's.
    void axes(const std::map<std::string, gamepad::PadAxes>& axes);
    /// The pads' motion; that of the pad whose axes stand for the player's is sent.
    void motions(const std::map<std::string, gamepad::Motion>& motions);
    /// Whether the pad whose axes stand for the player's has motion sensors, so the host gives
    /// the player a pad that carries motion.
    [[nodiscard]] static bool moves(const std::map<std::string, gamepad::PadAxes>& axes,
                                    const std::map<std::string, gamepad::Motion>& motions);
    /// The touch controls' sticks, which the host gets in place of a pad's while they lean.
    void touchSticks(const gamepad::Sticks& sticks);
    /// The Shooter's mouse buttons held, and its look moved `lookDp` across and down since the
    /// last frame, which moves the mouse by `touch::lookCountsPerDp` counts a dp.
    void touchMouse(std::uint8_t buttons, std::pair<float, float> lookDp);
    /// The pads' own mouse (`PadMouse`): motion in counts, a place across and down the picture from
    /// 0 to 1, kept until the pointer moves, a button held until it is let go, and the wheel.
    void nudge(int dx, int dy);
    void point(double x, double y);
    void press(input::MouseButton button, bool down);
    void turn(int notches);
    /// The keyboard's keys held this frame (USB usages). A key held when a menu took the controls,
    /// such as the Shift-Tab that closes it, stays here until it is let go.
    void keys(const std::vector<std::uint8_t>& held);
    /// The keys held now made a shortcut this openSU acted on: they stay here until let go.
    void keepKeys();
    /// The pointer's frame, with the picture drawn at `picture` in the window; while `held` (the
    /// game hides its cursor and the window holds the pointer), its motion instead of its place.
    void pointer(const PointerFrame& frame, const display::Placed& picture, bool held);
    /// Lets go of the pointer's buttons, as when fingers play the touch controls, not the picture.
    void releasePointer();
    /// Lets go of everything, as when a menu takes the controls.
    void release();

    /// The pad, keys and pointer as they stand this frame; the presses this frame ended are let go
    /// from the next one.
    struct State {
        stream::wire::PadState pad;
        /// From a pad with motion sensors only.
        std::optional<stream::wire::PadMotion> motion;
        stream::wire::KeyState keys;
        stream::wire::MouseState mouse;
    };
    [[nodiscard]] State take();

  private:
    /// Moves the mouse by part counts, sent as they add up to whole ones.
    void move(float acrossCounts, float downCounts);
    /// Stops the motion's turn, which the host's pad would otherwise keep.
    void still();

    /// Buttons held (bit `gamepad::Button` value), and those let go this frame after a press in it.
    std::uint32_t held_{0};
    std::uint32_t endedThisFrame_{0};
    std::uint32_t pressedThisFrame_{0};
    /// Every button as the pads hold it, and the buttons of chords from `kept` still held.
    std::uint32_t down_{0};
    std::uint32_t chorded_{0};
    std::uint32_t chordedThisFrame_{0};
    /// Stick directions held, as the left stick at full travel when no pad reports its axes.
    std::uint32_t stickHeld_{0};
    /// The first pad's axes, when a pad reports them.
    std::optional<gamepad::PadAxes> axes_;
    /// Which pad that is.
    std::string axesPad_;
    /// Its motion, once a pad with motion sensors reported it.
    std::optional<stream::wire::PadMotion> motion_;
    gamepad::Sticks touchSticks_{};
    std::uint8_t touchButtons_{0};
    std::uint8_t padButtons_{0};
    /// Where the pointer last was in the window; its place is sent when it changes.
    std::optional<ui::Point> pointed_;
    /// The motion's part counts, kept until they add up to one.
    std::pair<float, float> moveRest_{};
    stream::wire::MouseState mouse_;
    /// The keys sent this frame, and those this openSU keeps until they are let go.
    std::vector<std::uint8_t> keysSent_;
    std::vector<std::uint8_t> keysKept_;
    /// A shortcut or a menu took the keys: whatever is held at the next `keys` is kept.
    bool keepHeld_{false};
    /// The pointer's buttons that went down this frame, held for it even when let go in it.
    std::uint8_t clicked_{0};
    /// The wheel's part notch, kept until it adds up to one.
    float wheelRest_{0};
};

} // namespace opensu::app
