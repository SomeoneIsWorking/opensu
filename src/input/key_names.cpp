#include "key_names.hpp"

#include <algorithm>
#include <array>
#include <cctype>

#if defined(__linux__)
#include <linux/input-event-codes.h>
#endif

namespace opensu::input {
namespace {

struct NamedKey {
    int key;
    const char* name;
};

constexpr std::array<NamedKey, 25> namedKeys{{
    {keys::Menu, "Menu"},         {keys::Up, "Up"},
    {keys::Down, "Down"},         {keys::Left, "Left"},
    {keys::Right, "Right"},       {keys::Enter, "Enter"},
    {keys::Space, "Space"},       {keys::Escape, "Esc"},
    {keys::Tab, "Tab"},           {keys::Backspace, "Backspace"},
    {keys::LeftBracket, "["},     {keys::RightBracket, "]"},
    {keys::Slash, "/"},           {keys::Comma, ","},
    {keys::Period, "."},          {keys::Semicolon, ";"},
    {keys::Minus, "-"},           {keys::Equal, "="},
    {keys::Home, "Home"},         {keys::End, "End"},
    {keys::PageUp, "PageUp"},     {keys::PageDown, "PageDown"},
    {keys::VolumeUp, "VolumeUp"}, {keys::VolumeDown, "VolumeDown"},
    {keys::Mute, "Mute"},
}};

constexpr std::size_t bindableCount = namedKeys.size() + 26 + 10 + 12;

constexpr std::array<int, bindableCount> bindable = [] {
    std::array<int, bindableCount> out{};
    std::size_t at = 0;
    for (const NamedKey& named : namedKeys) {
        out[at++] = named.key;
    }
    for (int key = keys::A; key <= keys::Z; ++key) {
        out[at++] = key;
    }
    for (int key = keys::Zero; key <= keys::Nine; ++key) {
        out[at++] = key;
    }
    for (int key = keys::F1; key <= keys::F12; ++key) {
        out[at++] = key;
    }
    return out;
}();

std::string lowered(std::string_view text) {
    std::string out{text};
    std::ranges::transform(out, out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

struct X11Name {
    int key;
    const char* name;
};

constexpr std::array<X11Name, 17> x11Specials{{
    {keys::Enter, "Return"},
    {keys::Escape, "Escape"},
    {keys::Backspace, "BackSpace"},
    {keys::Space, "space"},
    {keys::LeftBracket, "bracketleft"},
    {keys::RightBracket, "bracketright"},
    {keys::Slash, "slash"},
    {keys::Comma, "comma"},
    {keys::Period, "period"},
    {keys::Semicolon, "semicolon"},
    {keys::Minus, "minus"},
    {keys::Equal, "equal"},
    {keys::PageUp, "Prior"},
    {keys::PageDown, "Next"},
    {keys::VolumeUp, "XF86AudioRaiseVolume"},
    {keys::VolumeDown, "XF86AudioLowerVolume"},
    {keys::Mute, "XF86AudioMute"},
}};

constexpr std::array<int, 4> modifiers{keys::LeftShift, keys::RightShift, keys::LeftControl,
                                       keys::RightControl};

} // namespace

Modifier modifierOf(int key) noexcept {
    if (key == keys::LeftControl || key == keys::RightControl) {
        return Modifier::Ctrl;
    }
    if (key == keys::LeftShift || key == keys::RightShift) {
        return Modifier::Shift;
    }
    return Modifier::Neither;
}

std::span<const int> modifierKeys() noexcept {
    return modifiers;
}

std::optional<std::string> keyName(int key) {
    for (const NamedKey& named : namedKeys) {
        if (named.key == key) {
            return std::string{named.name};
        }
    }
    if ((key >= keys::A && key <= keys::Z) || (key >= keys::Zero && key <= keys::Nine)) {
        return std::string(1, static_cast<char>(key));
    }
    if (key >= keys::F1 && key <= keys::F12) {
        return "F" + std::to_string(key - keys::F1 + 1);
    }
    return std::nullopt;
}

std::span<const int> bindableKeys() noexcept {
    return bindable;
}

std::string describe(const Combo& combo) {
    return std::string{combo.ctrl ? "Ctrl+" : ""} + (combo.shift ? "Shift+" : "") +
           (combo.alt ? "Alt+" : "") + keyName(combo.key).value_or("?");
}

std::optional<Combo> comboNamed(std::string_view text) {
    Combo combo;
    std::string rest = lowered(text);
    for (bool more = true; more;) {
        more = false;
        if (rest.starts_with("ctrl+")) {
            combo.ctrl = true;
            rest.erase(0, 5);
            more = true;
        } else if (rest.starts_with("shift+")) {
            combo.shift = true;
            rest.erase(0, 6);
            more = true;
        } else if (rest.starts_with("alt+")) {
            combo.alt = true;
            rest.erase(0, 4);
            more = true;
        }
    }
    for (const int key : bindableKeys()) {
        if (lowered(keyName(key).value_or("")) == rest) {
            combo.key = key;
            return combo;
        }
    }
    return std::nullopt;
}

std::string x11Name(int key) {
    switch (key) {
    case keys::LeftShift:
        return "Shift_L";
    case keys::RightShift:
        return "Shift_R";
    case keys::LeftControl:
        return "Control_L";
    case keys::RightControl:
        return "Control_R";
    case keys::LeftAlt:
        return "Alt_L";
    case keys::RightAlt:
        return "Alt_R";
    default:
        break;
    }
    for (const X11Name& special : x11Specials) {
        if (special.key == key) {
            return special.name;
        }
    }
    if (key >= keys::A && key <= keys::Z) {
        return std::string(1, static_cast<char>(std::tolower(key)));
    }
    // Digits, F-keys, the arrows, Tab, Menu, Home and End are spelled as their caps are.
    return keyName(key).value_or("");
}

#if defined(__linux__)
std::uint16_t evdevCode(int key) noexcept {
    constexpr std::array<std::uint16_t, 26> letters{
        KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I, KEY_J, KEY_K, KEY_L, KEY_M,
        KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R, KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z};
    constexpr std::array<std::uint16_t, 10> digits{KEY_0, KEY_1, KEY_2, KEY_3, KEY_4,
                                                   KEY_5, KEY_6, KEY_7, KEY_8, KEY_9};
    constexpr std::array<std::uint16_t, 12> functions{KEY_F1, KEY_F2,  KEY_F3,  KEY_F4,
                                                      KEY_F5, KEY_F6,  KEY_F7,  KEY_F8,
                                                      KEY_F9, KEY_F10, KEY_F11, KEY_F12};
    constexpr std::array<std::pair<int, std::uint16_t>, 31> others{{
        {keys::Menu, KEY_COMPOSE},
        {keys::Up, KEY_UP},
        {keys::Down, KEY_DOWN},
        {keys::Left, KEY_LEFT},
        {keys::Right, KEY_RIGHT},
        {keys::Enter, KEY_ENTER},
        {keys::Space, KEY_SPACE},
        {keys::Escape, KEY_ESC},
        {keys::Tab, KEY_TAB},
        {keys::Backspace, KEY_BACKSPACE},
        {keys::LeftBracket, KEY_LEFTBRACE},
        {keys::RightBracket, KEY_RIGHTBRACE},
        {keys::Slash, KEY_SLASH},
        {keys::Comma, KEY_COMMA},
        {keys::Period, KEY_DOT},
        {keys::Semicolon, KEY_SEMICOLON},
        {keys::Minus, KEY_MINUS},
        {keys::Equal, KEY_EQUAL},
        {keys::Home, KEY_HOME},
        {keys::End, KEY_END},
        {keys::PageUp, KEY_PAGEUP},
        {keys::PageDown, KEY_PAGEDOWN},
        {keys::VolumeUp, KEY_VOLUMEUP},
        {keys::VolumeDown, KEY_VOLUMEDOWN},
        {keys::Mute, KEY_MUTE},
        {keys::LeftShift, KEY_LEFTSHIFT},
        {keys::RightShift, KEY_RIGHTSHIFT},
        {keys::LeftControl, KEY_LEFTCTRL},
        {keys::RightControl, KEY_RIGHTCTRL},
        {keys::LeftAlt, KEY_LEFTALT},
        {keys::RightAlt, KEY_RIGHTALT},
    }};
    if (key >= keys::A && key <= keys::Z) {
        return letters.at(static_cast<std::size_t>(key - keys::A));
    }
    if (key >= keys::Zero && key <= keys::Nine) {
        return digits.at(static_cast<std::size_t>(key - keys::Zero));
    }
    if (key >= keys::F1 && key <= keys::F12) {
        return functions.at(static_cast<std::size_t>(key - keys::F1));
    }
    for (const auto& [named, code] : others) {
        if (named == key) {
            return code;
        }
    }
    return 0;
}
#endif

} // namespace opensu::input
