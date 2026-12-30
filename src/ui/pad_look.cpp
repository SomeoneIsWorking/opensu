#include "pad_look.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace opensu::ui {
namespace {

using gpu2d::Colour;

/// The body and shade of the drawings (port-assets, `sets/controllers`), the dark ones' and the
/// Joy-Cons' two.
constexpr Colour drawnBody{0xF1, 0xF2, 0xF4, 255};
constexpr Colour drawnShade{0xD3, 0xD5, 0xDB, 255};
constexpr Colour darkBody{0x44, 0x46, 0x4E, 255};
constexpr Colour darkShade{0x2A, 0x2B, 0x30, 255};
constexpr std::array drawnJoyCons{Colour{0x2F, 0xB4, 0xE0, 255}, Colour{0xF2, 0x56, 0x4B, 255}};

constexpr std::array colours{
    PadColour{"", "None", drawnBody, drawnShade},
    PadColour{"white", "White", drawnBody, drawnShade},
    PadColour{"black", "Black", {0x4A, 0x4C, 0x55, 255}, {0x35, 0x36, 0x3D, 255}},
    PadColour{"red", "Red", {0xE2, 0x3B, 0x3B, 255}, {0xB3, 0x27, 0x2B, 255}},
    PadColour{"orange", "Orange", {0xF5, 0x8A, 0x33, 255}, {0xCB, 0x68, 0x1C, 255}},
    PadColour{"yellow", "Yellow", {0xF6, 0xCB, 0x3C, 255}, {0xCF, 0xA2, 0x1E, 255}},
    PadColour{"green", "Green", {0x4F, 0xB8, 0x62, 255}, {0x35, 0x91, 0x48, 255}},
    PadColour{"blue", "Blue", {0x3D, 0x7D, 0xEB, 255}, {0x28, 0x5D, 0xBD, 255}},
    PadColour{"purple", "Purple", {0x94, 0x63, 0xEA, 255}, {0x70, 0x45, 0xBF, 255}},
    PadColour{"pink", "Pink", {0xF4, 0x84, 0xB6, 255}, {0xCF, 0x5F, 0x92, 255}}};

constexpr std::array playerColours{Colour{0x7F, 0xE0, 0xFF, 255}, Colour{0xFF, 0xCE, 0x5E, 255},
                                   Colour{0xFF, 0x9D, 0xB8, 255}, Colour{0x9D, 0xF0, 0xA8, 255}};

bool names(std::string_view name, std::string_view part) noexcept {
    return name.find(part) != std::string_view::npos;
}

} // namespace

PadMake padMake(std::string_view name, gamepad::JoyCons joyCons, bool own) noexcept {
    if (own) {
        return PadMake::Handheld;
    }
    if (joyCons != gamepad::JoyCons::None || names(name, "Joy-Con")) {
        return PadMake::JoyCons;
    }
    // Sony's own names: a DualShock 4 is called "Wireless Controller" and nothing more.
    if (names(name, "DualSense") || names(name, "DUALSHOCK") || names(name, "DualShock") ||
        names(name, "PLAYSTATION") || names(name, "Sony") || name == "Wireless Controller") {
        return PadMake::PlayStation;
    }
    return names(name, "Pro Controller") ? PadMake::SwitchPro : PadMake::Xbox;
}

std::string_view padDrawing(PadMake make) noexcept {
    switch (make) {
    case PadMake::PlayStation:
        return "controllers/playstation.svg";
    case PadMake::SwitchPro:
        return "controllers/switch_pro.svg";
    case PadMake::JoyCons:
        return "controllers/joy_cons.svg";
    case PadMake::Handheld:
        return "controllers/rog_ally.svg";
    case PadMake::Xbox:
        break;
    }
    return "controllers/xbox.svg";
}

std::span<const PadColour> padColours() noexcept {
    return colours;
}

const PadColour& padColour(std::string_view key) noexcept {
    const auto* const found = std::ranges::find(colours, key, &PadColour::key);
    return found == colours.end() ? colours.front() : *found;
}

std::vector<svg::ColourSwap> padSwaps(const PadColour& colour) {
    if (colour.key.empty()) {
        return {};
    }
    std::vector<svg::ColourSwap> swaps{{drawnBody, colour.body},
                                       {drawnShade, colour.shade},
                                       {darkBody, colour.body},
                                       {darkShade, colour.shade}};
    for (const Colour& half : drawnJoyCons) {
        swaps.push_back({half, colour.body});
    }
    return swaps;
}

gpu2d::Colour padBadge(const PadColour& colour, std::size_t player) noexcept {
    return colour.key.empty() ? playerColours.at((player - 1) % playerColours.size()) : colour.body;
}

} // namespace opensu::ui
