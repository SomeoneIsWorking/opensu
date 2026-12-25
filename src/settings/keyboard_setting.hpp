// keyboard_setting — settings.json's name, and its `keyboard` keys, the on-screen keyboard's style,
// size, language and how see-through it is. Its own library, so opensu-input-method reads and keeps
// them without the shell's settings and their dependencies.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json_fwd.hpp>

#include "input/keyboard_style.hpp"

namespace opensu::settings {

/// The settings file's name in the config directory.
inline constexpr std::string_view settingsFile = "settings.json";

/// settings.json's key for the keyboard style.
inline constexpr std::string_view keyboardStyleKey = "keyboard";
/// Its key for the keyboard's size, in percent.
inline constexpr std::string_view keyboardSizeKey = "keyboardSize";
/// Its key for the language of the letters, absent for the system's.
inline constexpr std::string_view keyboardLanguageKey = "keyboardLanguage";
/// Its key for how see-through the touch keyboard is, in percent.
inline constexpr std::string_view keyboardSeeThroughKey = "keyboardSeeThrough";

/// The keyboard `document` (read from `file`) names; the daisy wheel at its default size for what
/// it does not name, or names wrongly, which is reported.
[[nodiscard]] input::KeyboardChoice keyboardChoiceIn(const nlohmann::json& document,
                                                     std::string_view file);

/// Puts `choice` under its keys in `document`.
void putKeyboardChoice(nlohmann::json& document, const input::KeyboardChoice& choice);

/// The keyboard the settings file at `file` names; nothing without a settings file there.
[[nodiscard]] std::optional<input::KeyboardChoice>
readKeyboardChoice(const std::filesystem::path& file);

/// Keeps `choice` in the settings file at `file`, its other settings as they are. False with
/// `error` when it cannot, or when what is there is not a settings file, which is left alone.
[[nodiscard]] bool writeKeyboardChoice(const std::filesystem::path& file,
                                       const input::KeyboardChoice& choice, std::string& error);

} // namespace opensu::settings
