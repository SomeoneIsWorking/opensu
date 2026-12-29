// event — the controls and state changes every controller source reports, whatever reads the
// device.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace opensu::gamepad {

/// A named control, presentation-facing rather than device-facing.
enum class Button : std::uint8_t {
    None,
    A,
    B,
    X,
    Y,
    L1,
    R1,
    L2,
    R2,
    L3,
    R3,
    Select,
    Start,
    Guide,
    Up,
    Down,
    Left,
    Right,
    /// The back buttons, as Steam names them: L4 and R4 the upper pair (the ROG Ally's M2 and M1,
    /// an Elite pad's P3 and P1), L5 and R5 the lower. The virtual pad has none.
    L4,
    R4,
    L5,
    R5,
    /// Opens the search; no pad button is bound to it (the options panel has its entry).
    Search,
    /// The runner's Rotate screen touch button; it is no pad's and reaches no game.
    Rotate,
    /// A handheld's quick settings button (the ROG Ally's right button beside the screen,
    /// `KEY_PROG1`); it opens the quick settings, starts that machine's chords and reaches no game.
    QuickMenu,
};

/// The control's lowercase spelling ("up", "l2", "select"), as the control channel and the settings
/// file write it; empty for `None`.
[[nodiscard]] std::string_view name(Button button);
/// The control spelled `text`, or `None` for another spelling.
[[nodiscard]] Button buttonNamed(std::string_view text) noexcept;

/// One of a pad's two sticks, as a mapping takes it.
enum class Stick : std::uint8_t { Left, Right };
inline constexpr std::array bothSticks{Stick::Left, Stick::Right};

/// The stick's spelling in the settings file: "left" or "right".
[[nodiscard]] std::string_view name(Stick stick) noexcept;
/// The stick spelled `text`, or nothing for another spelling.
[[nodiscard]] std::optional<Stick> stickNamed(std::string_view text) noexcept;

/// The prompt glyph for a control, as the reference labels its buttons.
[[nodiscard]] std::string_view prompt(Button button);

/// What a control is, in words, for a player who does not know its glyph ("Lower right back
/// button" for R5); empty for `None`.
[[nodiscard]] std::string_view spokenName(Button button);

/// One input state change.
struct Event {
    enum class Kind : std::uint8_t {
        Button,
        Connected,
        Disconnected,
        /// A pad that points (a Wii Remote's camera) moved on or off the screen.
        Pointer,
        /// That pad's pointer button (the remote's A) went down (`pressed`) or up.
        PointerButton,
        /// `button` was held alone (`pressed` always): a pad said so in one signal, or `ChordGate`
        /// told it once the button was let go.
        Held,
    };

    Kind kind{Kind::Button};
    Button button{Button::None};
    bool pressed{false};
    /// A direction from the left stick rather than the d-pad.
    bool stick{false};
    /// The controller's name, for Connected and Disconnected.
    std::string device{};
    /// Which pad the event came from (`PadInfo::id`); empty for keys and the control channel.
    std::string source{};
    /// For Pointer: whether the pad points at the screen, and where, from 0 to 1 across and down.
    bool onScreen{false};
    float x{};
    float y{};
};

} // namespace opensu::gamepad
