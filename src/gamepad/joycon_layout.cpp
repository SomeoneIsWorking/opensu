#include "joycon_layout.hpp"

#include <linux/input-event-codes.h>

namespace opensu::gamepad {

namespace {

constexpr std::uint16_t nintendoVendor = 0x057e;
constexpr std::uint16_t leftJoyCon = 0x2006;
constexpr std::uint16_t rightJoyCon = 0x2007;

/// Where an input of a half held sideways goes; `negate` flips an axis.
struct Turned {
    std::uint16_t code;
    bool negate{false};
};

/// The left half turned a quarter anticlockwise: its rail, on the right, goes up.
std::optional<Turned> leftSideways(std::uint16_t type, std::uint16_t code) {
    if (type == EV_ABS) {
        switch (code) {
        case ABS_X:
            return Turned{ABS_Y, true};
        case ABS_Y:
            return Turned{ABS_X};
        default:
            return std::nullopt;
        }
    }
    switch (code) {
    case BTN_DPAD_RIGHT:
        return Turned{BTN_NORTH};
    case BTN_DPAD_UP:
        return Turned{BTN_WEST};
    case BTN_DPAD_LEFT:
        return Turned{BTN_SOUTH};
    case BTN_DPAD_DOWN:
        return Turned{BTN_EAST};
    case BTN_TR:
        return Turned{BTN_TL};
    case BTN_TR2:
        return Turned{BTN_TR};
    case BTN_SELECT:
        return Turned{BTN_START};
    case BTN_Z:
        return Turned{BTN_MODE};
    case BTN_THUMBL:
        return Turned{BTN_THUMBL};
    default:
        return std::nullopt;
    }
}

/// The right half turned a quarter clockwise: its rail, on the left, goes up.
std::optional<Turned> rightSideways(std::uint16_t type, std::uint16_t code) {
    if (type == EV_ABS) {
        switch (code) {
        case ABS_RX:
            return Turned{ABS_Y};
        case ABS_RY:
            return Turned{ABS_X, true};
        default:
            return std::nullopt;
        }
    }
    switch (code) {
    case BTN_NORTH:
        return Turned{BTN_EAST};
    case BTN_EAST:
        return Turned{BTN_SOUTH};
    case BTN_SOUTH:
        return Turned{BTN_WEST};
    case BTN_WEST:
        return Turned{BTN_NORTH};
    case BTN_TL:
        return Turned{BTN_TL};
    case BTN_TL2:
        return Turned{BTN_TR};
    case BTN_START:
    case BTN_MODE:
        return Turned{code};
    case BTN_THUMBR:
        return Turned{BTN_THUMBL};
    default:
        return std::nullopt;
    }
}

std::optional<Turned> placeOf(std::optional<JoyConSide> alone, JoyConSide from, std::uint16_t type,
                              std::uint16_t code) {
    if (!alone) {
        // SL and SR sit on the rail, between the halves.
        const bool rail =
            type == EV_KEY && (from == JoyConSide::Left ? code == BTN_TR || code == BTN_TR2
                                                        : code == BTN_TL || code == BTN_TL2);
        return rail ? std::nullopt : std::optional<Turned>{Turned{code}};
    }
    if (*alone != from) {
        return std::nullopt;
    }
    return from == JoyConSide::Left ? leftSideways(type, code) : rightSideways(type, code);
}

} // namespace

std::optional<JoyConSide> joyConSideOf(std::uint16_t vendor, std::uint16_t product) {
    if (vendor != nintendoVendor) {
        return std::nullopt;
    }
    if (product == leftJoyCon) {
        return JoyConSide::Left;
    }
    if (product == rightJoyCon) {
        return JoyConSide::Right;
    }
    return std::nullopt;
}

void JoyConHold::take(JoyConSide side, const PadEvent& in) {
    if (in.type != EV_KEY) {
        return;
    }
    const bool left = side == JoyConSide::Left;
    if (in.code == (left ? BTN_TR : BTN_TL)) {
        sl_ = in.value != 0;
    } else if (in.code == (left ? BTN_TR2 : BTN_TL2)) {
        sr_ = in.value != 0;
    } else if (in.code == (left ? BTN_TL : BTN_TR)) {
        shoulder_ = in.value != 0;
    }
}

JoyConLayout JoyConLayout::joined() {
    return JoyConLayout{std::nullopt};
}

JoyConLayout JoyConLayout::sideways(JoyConSide side) {
    return JoyConLayout{side};
}

std::optional<PadEvent> JoyConLayout::map(JoyConSide from, const PadEvent& in) const {
    if (in.type != EV_KEY && in.type != EV_ABS) {
        return in;
    }
    const std::optional<Turned> to = placeOf(alone_, from, in.type, in.code);
    if (!to) {
        return std::nullopt;
    }
    // hid-nintendo's sticks centre on 0.
    return PadEvent{in.type, to->code, to->negate ? -in.value : in.value};
}

PadCapabilities JoyConLayout::capabilities(JoyConSide from, const PadCapabilities& reports) const {
    PadCapabilities pad;
    pad.positionalFaces = reports.positionalFaces;
    for (const std::uint16_t key : reports.keys) {
        if (const std::optional<Turned> to = placeOf(alone_, from, EV_KEY, key)) {
            pad.keys.insert(to->code);
        }
    }
    for (const auto& [axis, range] : reports.axes) {
        if (const std::optional<Turned> to = placeOf(alone_, from, EV_ABS, axis)) {
            pad.axes.emplace(to->code, range);
        }
    }
    return pad;
}

} // namespace opensu::gamepad
