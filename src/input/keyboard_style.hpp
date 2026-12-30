// keyboard_style — the on-screen keyboard the player chose (Settings › Devices › Buttons and shortcuts, or
// the keyboard's own settings): the daisy wheel or the regular key grid, how the settings file
// spells it, its size, the language of its letters, and how see-through it is under a finger over a
// game.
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

/// Whose letters it has.
enum class KeyboardLanguage : std::uint8_t { English, Turkish };

inline constexpr std::array allKeyboardLanguages{KeyboardLanguage::English,
                                                 KeyboardLanguage::Turkish};

/// The language as the settings file spells it: "en", "tr".
[[nodiscard]] std::string_view key(KeyboardLanguage language) noexcept;

/// The language a spelling names, or nothing.
[[nodiscard]] std::optional<KeyboardLanguage>
keyboardLanguageOf(std::string_view spelling) noexcept;

/// The language in its own words, and in two letters: "Türkçe", "TR".
[[nodiscard]] std::string_view label(KeyboardLanguage language) noexcept;
[[nodiscard]] std::string_view shortLabel(KeyboardLanguage language) noexcept;

/// The one after it, round.
[[nodiscard]] KeyboardLanguage nextOf(KeyboardLanguage language) noexcept;

/// The keyboard's size in percent of the one it docks at by default.
inline constexpr int minKeyboardSize = 70;
inline constexpr int maxKeyboardSize = 300;
inline constexpr int defaultKeyboardSize = 100;
inline constexpr int keyboardSizeStep = 10;

/// How much of a game shows through the touch keyboard, in percent.
inline constexpr int minSeeThrough = 0;
inline constexpr int maxSeeThrough = 90;
inline constexpr int defaultSeeThrough = 60;
inline constexpr int seeThroughStep = 10;

/// What the player chose for the on-screen keyboard.
struct KeyboardChoice {
    KeyboardStyle style{KeyboardStyle::DaisyWheel};
    int size{defaultKeyboardSize};
    /// Nothing for the system's language.
    std::optional<KeyboardLanguage> language{};
    int seeThrough{defaultSeeThrough};

    bool operator==(const KeyboardChoice&) const = default;
};

} // namespace opensu::input
