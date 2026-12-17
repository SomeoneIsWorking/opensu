// button_map — one button mapping: what each pad button sends to the game, and the game chords (a
// held modifier and a partner) with what each does. A button sends virtual pad buttons, one,
// several pressed together, or none, a keyboard key (`Combo`), or the pad's gyro as the game's
// mouse while it is held (`GyroMouse`); a chord sends pad buttons or a key,
// or performs a shell action. A button left out sends itself. Kept at a setting layer, a map holds
// only what that layer sets: `overlay` lays one over the layers under it, button by button and
// chord by chord, and a chord sending nothing there takes away the one under it. Guide is openSU's
// and is never mapped. `forwardMap` turns a mapping into what the held pads apply.
#pragma once

#include <array>
#include <map>
#include <set>
#include <string>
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
/// The speeds offered, in percent.
inline constexpr std::array gyroMouseSpeeds{25, 50, 75, 100, 150, 200, 300, 400};
/// The speeds a mapping may keep, in percent.
inline constexpr int slowestGyroMouse = 10;
inline constexpr int fastestGyroMouse = 1000;

/// What a button sends: virtual pad buttons, a keyboard key with the Ctrl, Shift and Alt it
/// needs, or the gyro as the mouse while held.
using ButtonOutput = std::variant<PadOutput, Combo, GyroMouse>;

/// What a game chord does: presses virtual pad buttons, performs a shell action, or presses a
/// keyboard key.
using ChordOutput = std::variant<PadOutput, Action, Combo>;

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
/// A pad output as `describe` names it, "Esc key" or "Gyro mouse, 100%".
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
    /// Whether every button sends itself and there are no chords.
    [[nodiscard]] bool empty() const noexcept {
        return buttons_.empty() && chords_.empty();
    }

    /// Makes `button` send `output`, itself included, over what a layer under it sets. Empty when
    /// done, else why it is refused.
    [[nodiscard]] std::string setButton(gamepad::Button button, ButtonOutput output);
    /// Sets nothing for `button`, so a layer under it applies.
    void clearButton(gamepad::Button button);
    /// Makes `chord` do `output`, in place of what it did. Empty when done, else why it is refused.
    [[nodiscard]] std::string setChord(const PadChord& chord, ChordOutput output);
    void removeChord(const PadChord& chord);
    /// Takes away `chord` as a layer under it has it (`removes`).
    void blockChord(const PadChord& chord);

    /// Lays `over`, a more specific layer's map, over this one.
    void overlay(const ButtonMap& over);
    /// Leaves out the chords that only take away one under them.
    void dropBlocks();

    bool operator==(const ButtonMap&) const = default;

  private:
    std::map<gamepad::Button, ButtonOutput> buttons_;
    std::vector<ChordMapping> chords_;
};

/// What the held pads apply for `map`: its buttons and its chords that send pad buttons or keys,
/// less the chords `shell` binds, which stay the shell's. Keys apply where pads are read through
/// evdev; elsewhere a key output sends nothing. A gyro mouse button sends nothing to the game: the
/// shell moves the mouse (`GyroPointer`).
[[nodiscard]] gamepad::ForwardMap forwardMap(const ButtonMap& map, const Shortcuts& shell);

} // namespace opensu::input
