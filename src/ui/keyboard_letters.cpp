#include "keyboard_letters.hpp"

#include <algorithm>

namespace opensu::ui {
namespace {

/// Whether `byte` goes on with a UTF-8 character begun before it.
bool continues(char byte) noexcept {
    return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U;
}

} // namespace

void eraseLast(std::string& text) noexcept {
    while (!text.empty() && continues(text.back())) {
        text.pop_back();
    }
    if (!text.empty()) {
        text.pop_back();
    }
}

std::string_view withoutFirst(std::string_view text) noexcept {
    std::size_t first = std::min<std::size_t>(1, text.size());
    while (first < text.size() && continues(text[first])) {
        ++first;
    }
    return text.substr(first);
}

} // namespace opensu::ui
