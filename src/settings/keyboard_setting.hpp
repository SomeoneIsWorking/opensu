// keyboard_setting — settings.json's name, and its `keyboard` key, the on-screen keyboard's style.
// Its own library, so opensu-input-method reads it without the shell's settings and their
// dependencies.
#pragma once

#include <filesystem>
#include <string_view>

#include <nlohmann/json_fwd.hpp>

#include "input/keyboard_style.hpp"

namespace opensu::settings {

/// The settings file's name in the config directory.
inline constexpr std::string_view settingsFile = "settings.json";

/// settings.json's key for the keyboard style.
inline constexpr std::string_view keyboardStyleKey = "keyboard";

/// The style `document` (read from `file`) names; the daisy wheel when it names none or one that
/// is not a style, which is reported.
[[nodiscard]] input::KeyboardStyle keyboardStyleIn(const nlohmann::json& document,
                                                   std::string_view file);

/// The style the settings file at `file` names; the daisy wheel without one.
[[nodiscard]] input::KeyboardStyle readKeyboardStyle(const std::filesystem::path& file);

} // namespace opensu::settings
