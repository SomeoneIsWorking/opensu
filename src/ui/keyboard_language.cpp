#include "keyboard_language.hpp"

#include <memory>
#include <optional>
#include <string_view>

#include <SDL3/SDL_locale.h>
#include <SDL3/SDL_stdinc.h>

namespace opensu::ui {

input::KeyboardLanguage systemKeyboardLanguage() {
    const std::unique_ptr<SDL_Locale*, decltype(&SDL_free)> locales{
        SDL_GetPreferredLocales(nullptr), &SDL_free};
    for (SDL_Locale** locale = locales.get(); locale != nullptr && *locale != nullptr; ++locale) {
        if (const std::optional<input::KeyboardLanguage> language =
                input::keyboardLanguageOf((*locale)->language)) {
            // English shown in Turkey still needs the letters of the names there.
            const char* country = (*locale)->country;
            return country != nullptr && std::string_view{country} == "TR"
                       ? input::KeyboardLanguage::Turkish
                       : *language;
        }
    }
    return input::KeyboardLanguage::English;
}

} // namespace opensu::ui
