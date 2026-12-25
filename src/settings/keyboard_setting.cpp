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

/// A keyboard's percentage: what it is, where it is kept and its range.
struct Percent {
    std::string_view name;
    std::string_view key;
    int low;
    int high;
    int usual;
};

constexpr Percent sizes{"keyboard size", keyboardSizeKey, input::minKeyboardSize,
                        input::maxKeyboardSize, input::defaultKeyboardSize};
constexpr Percent seeThroughs{"keyboard's see-through amount", keyboardSeeThroughKey,
                              input::minSeeThrough, input::maxSeeThrough, input::defaultSeeThrough};

int percentIn(const json& document, std::string_view file, const Percent& percent) {
    const auto found = document.find(percent.key);
    if (found == document.end()) {
        return percent.usual;
    }
    if (found->is_number_integer()) {
        const auto value = found->get<std::int64_t>();
        if (value >= percent.low && value <= percent.high) {
            return static_cast<int>(value);
        }
    }
    lucent::warn("settings", "{}: {} is not a {}; using {}%", file, found->dump(), percent.name,
                 percent.usual);
    return percent.usual;
}

std::optional<input::KeyboardLanguage> languageIn(const json& document, std::string_view file) {
    const auto found = document.find(keyboardLanguageKey);
    if (found == document.end()) {
        return std::nullopt;
    }
    std::optional<input::KeyboardLanguage> language;
    if (found->is_string()) {
        language = input::keyboardLanguageOf(found->get<std::string>());
    }
    if (!language) {
        lucent::warn("settings", "{}: {} is not a keyboard language; using the system's", file,
                     found->dump());
    }
    return language;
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
    return input::KeyboardChoice{.style = styleIn(document, file),
                                 .size = percentIn(document, file, sizes),
                                 .language = languageIn(document, file),
                                 .seeThrough = percentIn(document, file, seeThroughs)};
}

void putKeyboardChoice(json& document, const input::KeyboardChoice& choice) {
    document[std::string{keyboardStyleKey}] = std::string{input::key(choice.style)};
    document[std::string{keyboardSizeKey}] = choice.size;
    document[std::string{keyboardSeeThroughKey}] = choice.seeThrough;
    if (choice.language) {
        document[std::string{keyboardLanguageKey}] = std::string{input::key(*choice.language)};
    } else {
        document.erase(std::string{keyboardLanguageKey});
    }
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
    putKeyboardChoice(document, choice);
    return fileio::writeWhole(file, document.dump(2) + "\n", error);
}

} // namespace opensu::settings
