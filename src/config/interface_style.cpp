#include "interface_style.hpp"

namespace opensu::config {

std::string_view key(InterfaceStyle style) noexcept {
    switch (style) {
    case InterfaceStyle::Tiles:
        return "tiles";
    case InterfaceStyle::Showcase:
        return "showcase";
    case InterfaceStyle::Wall:
        return "wall";
    case InterfaceStyle::Split:
        return "split";
    }
    return "tiles";
}

std::optional<InterfaceStyle> interfaceStyleOf(std::string_view text) noexcept {
    for (const InterfaceStyle style : allInterfaceStyles) {
        if (key(style) == text) {
            return style;
        }
    }
    return std::nullopt;
}

std::string_view label(InterfaceStyle style) noexcept {
    switch (style) {
    case InterfaceStyle::Tiles:
        return "Tiles";
    case InterfaceStyle::Showcase:
        return "Showcase";
    case InterfaceStyle::Wall:
        return "Wall";
    case InterfaceStyle::Split:
        return "Split";
    }
    return "Tiles";
}

std::string_view summary(InterfaceStyle style) noexcept {
    switch (style) {
    case InterfaceStyle::Tiles:
        return "tiles over a dock";
    case InterfaceStyle::Showcase:
        return "the game's art fills the screen";
    case InterfaceStyle::Wall:
        return "covers edge to edge";
    case InterfaceStyle::Split:
        return "a list beside the game's page";
    }
    return "tiles over a dock";
}

} // namespace opensu::config
