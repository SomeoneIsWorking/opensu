#include "keyboard_setting.hpp"

#include <fstream>
#include <iterator>
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "lucent/log.h"

namespace opensu::settings {

input::KeyboardStyle keyboardStyleIn(const nlohmann::json& document, std::string_view file) {
    const auto found = document.find(keyboardStyleKey);
    if (found == document.end()) {
        return input::KeyboardStyle::DaisyWheel;
    }
    if (found->is_string()) {
        if (const std::optional<input::KeyboardStyle> style =
                input::keyboardStyleOf(found->get<std::string>())) {
            return *style;
        }
    }
    lucent::warn("settings", "{}: {} is not a keyboard; using the daisy wheel", file,
                 found->dump());
    return input::KeyboardStyle::DaisyWheel;
}

input::KeyboardStyle readKeyboardStyle(const std::filesystem::path& file) {
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        return input::KeyboardStyle::DaisyWheel;
    }
    const std::string text{std::istreambuf_iterator<char>{in}, {}};
    const nlohmann::json document = nlohmann::json::parse(text, nullptr, false);
    if (!document.is_object()) {
        return input::KeyboardStyle::DaisyWheel;
    }
    return keyboardStyleIn(document, file.string());
}

} // namespace opensu::settings
