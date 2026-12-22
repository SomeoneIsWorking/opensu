// keyboard_style — the on-screen keyboard the player chose (Settings › Controls, or the keyboard's
// own settings): the daisy wheel or the regular key grid, how the settings file spells it, and its
// size.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace opensu::input {

enum class KeyboardStyle : std::uint8_t {
    /// Eight petals of four characters, picked with the left stick and typed with A, B, X and Y.
    DaisyWheel,
    /// A grid of keys walked with the D-pad.
    Regular,
};

inline constexpr std::array allKeyboardStyles{KeyboardStyle::DaisyWheel, KeyboardStyle::Regular};

/// The style as the settings file spells it: "daisy", "regular".
[[nodiscard]] std::string_view key(KeyboardStyle style) noexcept;

/// The style a spelling names, or nothing.
[[nodiscard]] std::optional<KeyboardStyle> keyboardStyleOf(std::string_view spelling) noexcept;

/// The style as the player reads it: "Daisy wheel", "Regular".
[[nodiscard]] std::string_view label(KeyboardStyle style) noexcept;

/// The keyboard's size in percent of the one it docks at by default.
inline constexpr int minKeyboardSize = 70;
inline constexpr int maxKeyboardSize = 300;
inline constexpr int defaultKeyboardSize = 100;
inline constexpr int keyboardSizeStep = 10;

/// What the player chose for the on-screen keyboard.
struct KeyboardChoice {
    KeyboardStyle style{KeyboardStyle::DaisyWheel};
    int size{defaultKeyboardSize};

    bool operator==(const KeyboardChoice&) const = default;
};

} // namespace opensu::input
