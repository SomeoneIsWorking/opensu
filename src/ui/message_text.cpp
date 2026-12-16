#include "message_text.hpp"

#include <cctype>

namespace opensu::ui {

std::string sentence(std::string_view text) {
    std::string made{text};
    while (!made.empty() && std::isspace(static_cast<unsigned char>(made.back())) != 0) {
        made.pop_back();
    }
    if (made.empty()) {
        return made;
    }
    if (!made.starts_with(OPENSU_DISPLAY_NAME)) {
        made.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(made.front())));
    }
    if (const char last = made.back(); last != '.' && last != '!' && last != '?') {
        made += '.';
    }
    return made;
}

} // namespace opensu::ui
