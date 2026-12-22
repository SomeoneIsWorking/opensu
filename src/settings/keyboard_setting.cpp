#include "keyboard_setting.hpp"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <system_error>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "lucent/log.h"

namespace opensu::settings {
namespace {

using json = nlohmann::json;

input::KeyboardStyle styleIn(const json& document, std::string_view file) {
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

int sizeIn(const json& document, std::string_view file) {
    const auto found = document.find(keyboardSizeKey);
    if (found == document.end()) {
        return input::defaultKeyboardSize;
    }
    if (found->is_number_integer()) {
        const auto size = found->get<std::int64_t>();
        if (size >= input::minKeyboardSize && size <= input::maxKeyboardSize) {
            return static_cast<int>(size);
        }
    }
    lucent::warn("settings", "{}: {} is not a keyboard size; using {}%", file, found->dump(),
                 input::defaultKeyboardSize);
    return input::defaultKeyboardSize;
}

/// The settings file's object; anything else when it holds none.
json documentAt(const std::filesystem::path& file) {
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        return {};
    }
    const std::string text{std::istreambuf_iterator<char>{in}, {}};
    return json::parse(text, nullptr, false);
}

} // namespace

input::KeyboardChoice keyboardChoiceIn(const json& document, std::string_view file) {
    return input::KeyboardChoice{.style = styleIn(document, file), .size = sizeIn(document, file)};
}

std::optional<input::KeyboardChoice> readKeyboardChoice(const std::filesystem::path& file) {
    const json document = documentAt(file);
    if (!document.is_object()) {
        return std::nullopt;
    }
    return keyboardChoiceIn(document, file.string());
}

bool writeKeyboardChoice(const std::filesystem::path& file, const input::KeyboardChoice& choice,
                         std::string& error) {
    json document = documentAt(file);
    if (!document.is_object()) {
        std::error_code ec;
        if (std::filesystem::exists(file, ec) || ec) {
            error = file.string() + " is not a settings file";
            return false;
        }
        document = json::object();
    }
    document[std::string{keyboardStyleKey}] = std::string{input::key(choice.style)};
    document[std::string{keyboardSizeKey}] = choice.size;
    return fileio::writeWhole(file, document.dump(2) + "\n", error);
}

} // namespace opensu::settings
