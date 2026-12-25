#include "keyboard_style.hpp"

#include <algorithm>
#include <cstddef>

namespace opensu::input {

std::string_view key(KeyboardStyle style) noexcept {
    switch (style) {
    case KeyboardStyle::DaisyWheel:
        return "daisy";
    case KeyboardStyle::Regular:
        return "regular";
    }
    return {};
}

std::optional<KeyboardStyle> keyboardStyleOf(std::string_view spelling) noexcept {
    const auto found = std::ranges::find_if(allKeyboardStyles, [spelling](KeyboardStyle style) {
        return key(style) == spelling;
    });
    return found == allKeyboardStyles.end() ? std::nullopt : std::optional{*found};
}

std::string_view label(KeyboardStyle style) noexcept {
    switch (style) {
    case KeyboardStyle::DaisyWheel:
        return "Daisy wheel";
    case KeyboardStyle::Regular:
        return "Regular";
    }
    return {};
}

std::string_view key(KeyboardLanguage language) noexcept {
    switch (language) {
    case KeyboardLanguage::English:
        return "en";
    case KeyboardLanguage::Turkish:
        return "tr";
    }
    return {};
}

std::optional<KeyboardLanguage> keyboardLanguageOf(std::string_view spelling) noexcept {
    const auto found =
        std::ranges::find_if(allKeyboardLanguages, [spelling](KeyboardLanguage language) {
            return key(language) == spelling;
        });
    return found == allKeyboardLanguages.end() ? std::nullopt : std::optional{*found};
}

std::string_view label(KeyboardLanguage language) noexcept {
    switch (language) {
    case KeyboardLanguage::English:
        return "English";
    case KeyboardLanguage::Turkish:
        return "Türkçe";
    }
    return {};
}

std::string_view shortLabel(KeyboardLanguage language) noexcept {
    switch (language) {
    case KeyboardLanguage::English:
        return "EN";
    case KeyboardLanguage::Turkish:
        return "TR";
    }
    return {};
}

KeyboardLanguage nextOf(KeyboardLanguage language) noexcept {
    return allKeyboardLanguages[(static_cast<std::size_t>(language) + 1) %
                                allKeyboardLanguages.size()];
}

} // namespace opensu::input
