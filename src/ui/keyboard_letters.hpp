// keyboard_letters — what the on-screen keyboard's letter keys type in each language, for the
// grid, the daisy wheel and the touch keyboard alike: the three rows of letters as that language's
// keyboards have them, each with its capital, and the wheel's letter sets.
#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "input/keyboard_style.hpp"

namespace opensu::ui {

/// One key's letter in UTF-8, and the same with Shift.
struct Letter {
    std::string_view plain;
    std::string_view capital;
};

inline constexpr std::size_t letterRows = 3;
/// A petal's four characters on each of the wheel's eight petals.
inline constexpr std::size_t wheelLetters = 32;

/// The rows of letters, top to bottom.
using LetterRows = std::array<std::span<const Letter>, letterRows>;

namespace letters {

inline constexpr std::array<Letter, 10> englishTop{{{"q", "Q"},
                                                    {"w", "W"},
                                                    {"e", "E"},
                                                    {"r", "R"},
                                                    {"t", "T"},
                                                    {"y", "Y"},
                                                    {"u", "U"},
                                                    {"i", "I"},
                                                    {"o", "O"},
                                                    {"p", "P"}}};
inline constexpr std::array<Letter, 9> englishMiddle{{{"a", "A"},
                                                      {"s", "S"},
                                                      {"d", "D"},
                                                      {"f", "F"},
                                                      {"g", "G"},
                                                      {"h", "H"},
                                                      {"j", "J"},
                                                      {"k", "K"},
                                                      {"l", "L"}}};
inline constexpr std::array<Letter, 7> englishBottom{
    {{"z", "Z"}, {"x", "X"}, {"c", "C"}, {"v", "V"}, {"b", "B"}, {"n", "N"}, {"m", "M"}}};

// Turkish Q.
inline constexpr std::array<Letter, 12> turkishTop{{{"q", "Q"},
                                                    {"w", "W"},
                                                    {"e", "E"},
                                                    {"r", "R"},
                                                    {"t", "T"},
                                                    {"y", "Y"},
                                                    {"u", "U"},
                                                    {"ı", "I"},
                                                    {"o", "O"},
                                                    {"p", "P"},
                                                    {"ğ", "Ğ"},
                                                    {"ü", "Ü"}}};
inline constexpr std::array<Letter, 11> turkishMiddle{{{"a", "A"},
                                                       {"s", "S"},
                                                       {"d", "D"},
                                                       {"f", "F"},
                                                       {"g", "G"},
                                                       {"h", "H"},
                                                       {"j", "J"},
                                                       {"k", "K"},
                                                       {"l", "L"},
                                                       {"ş", "Ş"},
                                                       {"i", "İ"}}};
inline constexpr std::array<Letter, 9> turkishBottom{{{"z", "Z"},
                                                      {"x", "X"},
                                                      {"c", "C"},
                                                      {"v", "V"},
                                                      {"b", "B"},
                                                      {"n", "N"},
                                                      {"m", "M"},
                                                      {"ö", "Ö"},
                                                      {"ç", "Ç"}}};

inline constexpr LetterRows english{englishTop, englishMiddle, englishBottom};
inline constexpr LetterRows turkish{turkishTop, turkishMiddle, turkishBottom};

inline constexpr std::array<Letter, wheelLetters> englishWheel{
    {{"a", "A"}, {"b", "B"}, {"c", "C"}, {"d", "D"}, {"e", "E"}, {"f", "F"}, {"g", "G"},
     {"h", "H"}, {"i", "I"}, {"j", "J"}, {"k", "K"}, {"l", "L"}, {"m", "M"}, {"n", "N"},
     {"o", "O"}, {"p", "P"}, {"q", "Q"}, {"r", "R"}, {"s", "S"}, {"t", "T"}, {"u", "U"},
     {"v", "V"}, {"w", "W"}, {"x", "X"}, {"y", "Y"}, {"z", "Z"}, {".", "!"}, {",", "?"},
     {"/", ":"}, {"-", ";"}, {"_", "&"}, {"'", "\""}}};
inline constexpr std::array<Letter, wheelLetters> turkishWheel{
    {{"a", "A"}, {"b", "B"}, {"c", "C"}, {"ç", "Ç"}, {"d", "D"}, {"e", "E"}, {"f", "F"},
     {"g", "G"}, {"ğ", "Ğ"}, {"h", "H"}, {"ı", "I"}, {"i", "İ"}, {"j", "J"}, {"k", "K"},
     {"l", "L"}, {"m", "M"}, {"n", "N"}, {"o", "O"}, {"ö", "Ö"}, {"p", "P"}, {"q", "Q"},
     {"r", "R"}, {"s", "S"}, {"ş", "Ş"}, {"t", "T"}, {"u", "U"}, {"ü", "Ü"}, {"v", "V"},
     {"w", "W"}, {"x", "X"}, {"y", "Y"}, {"z", "Z"}}};

} // namespace letters

[[nodiscard]] constexpr const LetterRows& lettersOf(input::KeyboardLanguage language) noexcept {
    return language == input::KeyboardLanguage::Turkish ? letters::turkish : letters::english;
}
/// The wheel's letters, clockwise from the top; a language with few leaves room for signs.
[[nodiscard]] constexpr std::span<const Letter, wheelLetters>
wheelLettersOf(input::KeyboardLanguage language) noexcept {
    return language == input::KeyboardLanguage::Turkish ? std::span{letters::turkishWheel}
                                                        : std::span{letters::englishWheel};
}

/// Takes the last character off `text`, whole.
void eraseLast(std::string& text) noexcept;
/// `text` without its first character.
[[nodiscard]] std::string_view withoutFirst(std::string_view text) noexcept;

} // namespace opensu::ui
