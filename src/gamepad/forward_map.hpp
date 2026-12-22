// forward_map — what a held pad's virtual pad sends for its buttons: each physical button's virtual
// buttons, and the game chords with the virtual buttons each holds while its partner is down. The
// shell builds it from the game's mapping (`input::forwardMap`); `PadTranslator` applies it to what
// the game reads, never to the shell's own controls. A button or chord may press keyboard keys
// instead, by evdev code, which a virtual keyboard sends. A stick is itself or still, as
// when it moves the mouse.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string_view>
#include <vector>

#include "chord_gate.hpp"
#include "event.hpp"

namespace opensu::gamepad {

/// The buttons the virtual pad carries: what a mapping takes from and sends.
inline constexpr std::array padButtons{Button::A,  Button::B,    Button::X,      Button::Y,
                                       Button::L1, Button::R1,   Button::L2,     Button::R2,
                                       Button::L3, Button::R3,   Button::Select, Button::Start,
                                       Button::Up, Button::Down, Button::Left,   Button::Right};

/// The back buttons a pad may have as well: a mapping takes them, the virtual pad has none.
inline constexpr std::array backButtons{Button::L4, Button::R4, Button::L5, Button::R5};
/// A back button as the pad's maker names it.
struct BackButton {
    Button button{Button::None};
    std::string_view name;
};
inline constexpr std::array namedBackButtons{
    BackButton{Button::L4, "L4"}, BackButton{Button::R4, "R4"}, BackButton{Button::L5, "L5"},
    BackButton{Button::R5, "R5"}};
/// A ROG Ally's two back buttons, M2 on the left and M1 on the right, which InputPlumber presents
/// as the upper ones (its rog_ally driver remaps btn_m1 to the right paddle).
inline constexpr std::array allyBackButtons{BackButton{Button::L4, "M2"},
                                            BackButton{Button::R4, "M1"}};

struct ForwardMap {
    /// The virtual buttons a physical button presses; a button not listed presses itself, and an
    /// empty set sends nothing.
    std::map<Button, std::set<Button>> buttons;
    /// The virtual buttons each game chord holds while its partner is held.
    std::map<Chord, std::set<Button>> chords;
    /// The keyboard keys (evdev codes, modifiers first) a physical button presses while held.
    std::map<Button, std::vector<std::uint16_t>> keys{};
    /// The keyboard keys each game chord holds while its partner is held.
    std::map<Chord, std::vector<std::uint16_t>> chordKeys{};
    /// The sticks the virtual pad keeps centred.
    std::set<Stick> stilled{};

    /// What `button` presses on the virtual pad.
    [[nodiscard]] std::set<Button> outputOf(Button button) const;
    /// Whether `button` presses virtual button `out`.
    [[nodiscard]] bool sends(Button button, Button out) const;
    /// The keyboard keys `button` presses.
    [[nodiscard]] std::vector<std::uint16_t> keysOf(Button button) const;
    /// Whether any button or chord presses a keyboard key.
    [[nodiscard]] bool pressesKeys() const noexcept {
        return !keys.empty() || !chordKeys.empty();
    }

    bool operator==(const ForwardMap&) const = default;
};

} // namespace opensu::gamepad
