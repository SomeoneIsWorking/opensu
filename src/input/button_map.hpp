// button_map — one button mapping: what each pad button sends to the game, and the game chords (a
// held modifier and a partner) with what each does. A button sends virtual pad buttons, one,
// several pressed together, or none, a keyboard key (`Combo`), or the pad's gyro as the game's
// mouse while it is held (`GyroMouse`), or a mouse button, or performs a shell action; a chord
// sends pad buttons or a key, or performs a shell action. A stick is itself or moves the game's
// mouse (`StickMouse`). A button or stick left out is itself. Kept at a setting layer, a map holds
// only what that layer sets: `overlay` lays one over the layers under it, button by button, stick
// by stick and chord by chord, and a chord sending nothing there takes away the one under it. Guide
// is openSU's and is never mapped. `forwardMap` turns a mapping into what the held pads apply.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "gamepad/event.hpp"
#include "gamepad/forward_map.hpp"
#include "key_names.hpp"
#include "shortcuts.hpp"

namespace opensu::input {

/// Virtual pad buttons pressed together; empty sends nothing.
using PadOutput = std::set<gamepad::Button>;

/// While its button is held, the pad's gyro moves the game's mouse: yaw across, pitch up and down
/// (docs/plans/gyro-mouse-on-hold.md). The button sends nothing to the game.
struct GyroMouse {
    /// How fast, in percent of `gyroMouseCountsPerDegree`.
    int speed{100};

    bool operator==(const GyroMouse&) const = default;
};

/// The mouse counts one degree of turn moves at 100 percent.
inline constexpr double gyroMouseCountsPerDegree = 10.0;
/// The gyro and stick mouse speeds offered, in percent.
inline constexpr std::array mouseSpeeds{25, 50, 75, 100, 150, 200, 300, 400};
/// The speeds a mapping may keep, in percent.
inline constexpr int slowestMouse = 10;
inline constexpr int fastestMouse = 1000;

/// What a pad's button does on the game's mouse: a mouse button pressed while it is held, or the
/// wheel turned one notch at each press.
enum class MouseButton : std::uint8_t { Left, Right, Middle, WheelUp, WheelDown };
inline constexpr std::array mouseButtons{MouseButton::Left, MouseButton::Right, MouseButton::Middle,
                                         MouseButton::WheelUp, MouseButton::WheelDown};

/// The wheel's notches `button` turns, positive away from the player; 0 for a button that presses.
[[nodiscard]] constexpr int wheelNotches(MouseButton button) noexcept {
    return button == MouseButton::WheelUp ? 1 : button == MouseButton::WheelDown ? -1 : 0;
}

/// The button's spelling in the settings file: "left", "right", "middle", "wheelUp" or "wheelDown".
[[nodiscard]] std::string_view spelling(MouseButton button) noexcept;
/// The button spelled `text`, or nothing for another spelling.
[[nodiscard]] std::optional<MouseButton> mouseButtonNamed(std::string_view text) noexcept;

/// What a button sends: virtual pad buttons, a keyboard key with the Ctrl, Shift and Alt it
/// needs, the gyro as the mouse while held, a mouse button, or nothing while it performs a shell
/// action a chord can (`takesPadChord`).
using ButtonOutput = std::variant<PadOutput, Combo, GyroMouse, MouseButton, Action>;

/// The stick moves the game's mouse and nothing else in the game (docs/plans/stick-as-mouse.md).
struct StickMouse {
    /// How fast, in percent of `app::PadMouse`'s own speeds.
    int speed{100};

    bool operator==(const StickMouse&) const = default;
};

/// What a stick does: the mouse, or nothing here for the stick itself.
using StickOutput = std::optional<StickMouse>;

/// What a game chord does: presses virtual pad buttons, performs a shell action, presses a
/// keyboard key, or clicks the mouse.
using ChordOutput = std::variant<PadOutput, Action, Combo, MouseButton>;

/// A game chord and what it does.
struct ChordMapping {
    PadChord chord;
    ChordOutput output;

    bool operator==(const ChordMapping&) const = default;
};

/// Whether a mapping can take `button`: the pad buttons the virtual pad carries, which it can
/// also send, and the back buttons.
[[nodiscard]] bool mappable(gamepad::Button button) noexcept;

/// Whether a chord kept with `output` takes away the one under it rather than doing anything.
[[nodiscard]] bool removes(const ChordOutput& output) noexcept;

/// "B", "Select + Start", "Nothing".
[[nodiscard]] std::string describe(const PadOutput& output,
                                   BackNames back = gamepad::namedBackButtons);
/// "Gyro mouse, 150%".
[[nodiscard]] std::string describe(const GyroMouse& output);
/// "Left click".
[[nodiscard]] std::string describe(MouseButton button);
/// "Mouse, 150%".
[[nodiscard]] std::string describe(const StickMouse& output);
/// "Left stick".
[[nodiscard]] std::string stickLabel(gamepad::Stick stick);
/// A pad output as `describe` names it, "Esc key", "Gyro mouse, 100%", "Left click" or the action.
[[nodiscard]] std::string describe(const ButtonOutput& output);
/// A pad output as `describe` names it, the action's name, or "Esc key".
[[nodiscard]] std::string describe(const ChordOutput& output);

class ButtonMap {
  public:
    /// What `button` sends.
    [[nodiscard]] ButtonOutput output(gamepad::Button button) const;
    /// The buttons that do not send themselves.
    [[nodiscard]] const std::map<gamepad::Button, ButtonOutput>& buttons() const noexcept {
        return buttons_;
    }
    [[nodiscard]] const std::vector<ChordMapping>& chords() const noexcept {
        return chords_;
    }
    /// What `chord` does, or null when the mapping has no such chord.
    [[nodiscard]] const ChordOutput* chord(const PadChord& chord) const;
    /// The buttons that make the gyro the mouse while held, with how fast.
    [[nodiscard]] std::map<gamepad::Button, GyroMouse> gyroMice() const;
    /// The buttons that press a mouse button.
    [[nodiscard]] std::map<gamepad::Button, MouseButton> clicks() const;
    /// The chords that click, each with its mouse button.
    [[nodiscard]] std::map<PadChord, MouseButton> chordClicks() const;
    /// The buttons that perform a shell action (`ShellApp` does them over the game); not Guide to
    /// the game, which the virtual pad sends.
    [[nodiscard]] std::map<gamepad::Button, Action> actions() const;
    /// The sticks set here, to the mouse or to themselves over what a layer under it sets.
    [[nodiscard]] const std::map<gamepad::Stick, StickOutput>& sticks() const noexcept {
        return sticks_;
    }
    /// What `stick` does.
    [[nodiscard]] StickOutput stick(gamepad::Stick stick) const;
    /// The sticks that are the mouse, with how fast.
    [[nodiscard]] std::map<gamepad::Stick, StickMouse> stickMice() const;
    /// Whether every button and stick is itself and there are no chords.
    [[nodiscard]] bool empty() const noexcept {
        return buttons_.empty() && sticks_.empty() && chords_.empty();
    }

    /// Makes `button` send `output`, itself included, over what a layer under it sets. Empty when
    /// done, else why it is refused.
    [[nodiscard]] std::string setButton(gamepad::Button button, ButtonOutput output);
    /// Sets nothing for `button`, so a layer under it applies.
    void clearButton(gamepad::Button button);
    /// Makes `stick` do `output`, itself included, over what a layer under it sets. Empty when
    /// done, else why it is refused.
    [[nodiscard]] std::string setStick(gamepad::Stick stick, StickOutput output);
    /// Sets nothing for `stick`, so a layer under it applies.
    void clearStick(gamepad::Stick stick);
    /// Makes `chord` do `output`, in place of what it did. Empty when done, else why it is refused.
    [[nodiscard]] std::string setChord(const PadChord& chord, ChordOutput output);
    void removeChord(const PadChord& chord);
    /// Takes away `chord` as a layer under it has it (`removes`).
    void blockChord(const PadChord& chord);

    /// Lays `over`, a more specific layer's map, over this one.
    void overlay(const ButtonMap& over);
    /// Leaves out the chords that only take away one under them.
    void dropBlocks();
    /// Makes the sticks and buttons that are the mouse themselves; the gyro mouse stays.
    void dropMouse();

    bool operator==(const ButtonMap&) const = default;

  private:
    std::map<gamepad::Button, ButtonOutput> buttons_;
    std::map<gamepad::Stick, StickOutput> sticks_;
    std::vector<ChordMapping> chords_;
};

/// The mouse-game preset: the left stick moves the mouse, R1 clicks and L1 right-clicks.
[[nodiscard]] ButtonMap mouseGamePreset();

/// What the held pads apply for `map`: its buttons and its chords that send pad buttons or keys,
/// less the chords `shell` binds, which stay the shell's. Keys apply where pads are read through
/// evdev; elsewhere a key output sends nothing. A gyro mouse or mouse button and a stick that is
/// the mouse send nothing to the game: the shell plays them (`app::PadMouse`).
[[nodiscard]] gamepad::ForwardMap forwardMap(const ButtonMap& map, const Shortcuts& shell);

} // namespace opensu::input
