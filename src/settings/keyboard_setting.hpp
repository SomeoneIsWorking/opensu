// keyboard_setting — settings.json's name, and its `keyboard` and `keyboardSize` keys, the
// on-screen keyboard's style and size. Its own library, so opensu-input-method reads and keeps them
// without the shell's settings and their dependencies.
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

/// The keyboard `document` (read from `file`) names; the daisy wheel at its default size for what
/// it does not name, or names wrongly, which is reported.
[[nodiscard]] input::KeyboardChoice keyboardChoiceIn(const nlohmann::json& document,
                                                     std::string_view file);

/// The keyboard the settings file at `file` names; nothing without a settings file there.
[[nodiscard]] std::optional<input::KeyboardChoice>
readKeyboardChoice(const std::filesystem::path& file);

/// Keeps `choice` in the settings file at `file`, its other settings as they are. False with
/// `error` when it cannot, or when what is there is not a settings file, which is left alone.
[[nodiscard]] bool writeKeyboardChoice(const std::filesystem::path& file,
                                       const input::KeyboardChoice& choice, std::string& error);

} // namespace opensu::settings
