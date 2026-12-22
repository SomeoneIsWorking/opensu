#include "event.hpp"

#include <array>
#include <utility>

namespace opensu::gamepad {

namespace {

constexpr std::array<std::pair<std::string_view, Button>, 24> names{{
    {"a", Button::A},           {"b", Button::B},           {"x", Button::X},
    {"y", Button::Y},           {"l1", Button::L1},         {"r1", Button::R1},
    {"l2", Button::L2},         {"r2", Button::R2},         {"l3", Button::L3},
    {"r3", Button::R3},         {"select", Button::Select}, {"start", Button::Start},
    {"guide", Button::Guide},   {"up", Button::Up},         {"down", Button::Down},
    {"left", Button::Left},     {"right", Button::Right},   {"search", Button::Search},
    {"rotate", Button::Rotate}, {"l4", Button::L4},         {"r4", Button::R4},
    {"l5", Button::L5},         {"r5", Button::R5},         {"quickmenu", Button::QuickMenu},
}};

} // namespace

std::string_view name(Button button) {
    for (const auto& [spelling, named] : names) {
        if (named == button) {
            return spelling;
        }
    }
    return {};
}

Button buttonNamed(std::string_view text) noexcept {
    for (const auto& [spelling, named] : names) {
        if (spelling == text) {
            return named;
        }
    }
    return Button::None;
}

std::string_view name(Stick stick) noexcept {
    return stick == Stick::Left ? "left" : "right";
}

std::optional<Stick> stickNamed(std::string_view text) noexcept {
    for (const Stick stick : bothSticks) {
        if (name(stick) == text) {
            return stick;
        }
    }
    return std::nullopt;
}

std::string_view prompt(Button button) {
    switch (button) {
    case Button::A:
        return "A";
    case Button::B:
        return "B";
    case Button::X:
        return "X";
    case Button::Y:
        return "Y";
    case Button::L1:
        return "LB";
    case Button::R1:
        return "RB";
    case Button::L2:
        return "LT";
    case Button::R2:
        return "RT";
    case Button::L3:
        return "L3";
    case Button::R3:
        return "R3";
    case Button::Select:
        return "SELECT";
    case Button::Start:
        return "START";
    case Button::Guide:
        return "GUIDE";
    case Button::Up:
        return "UP";
    case Button::Down:
        return "DOWN";
    case Button::Left:
        return "LEFT";
    case Button::Right:
        return "RIGHT";
    case Button::L4:
        return "L4";
    case Button::R4:
        return "R4";
    case Button::L5:
        return "L5";
    case Button::R5:
        return "R5";
    case Button::Search:
        return "SEARCH";
    case Button::Rotate:
        return "ROTATE";
    case Button::QuickMenu:
        return "QUICK";
    case Button::None:
        break;
    }
    return {};
}

std::string_view spokenName(Button button) {
    switch (button) {
    case Button::A:
        return "A button";
    case Button::B:
        return "B button";
    case Button::X:
        return "X button";
    case Button::Y:
        return "Y button";
    case Button::L1:
        return "Left bumper";
    case Button::R1:
        return "Right bumper";
    case Button::L2:
        return "Left trigger";
    case Button::R2:
        return "Right trigger";
    case Button::L3:
        return "Left stick press";
    case Button::R3:
        return "Right stick press";
    case Button::Select:
        return "Select";
    case Button::Start:
        return "Start";
    case Button::Guide:
        return "Guide button";
    case Button::Up:
        return "D-pad up";
    case Button::Down:
        return "D-pad down";
    case Button::Left:
        return "D-pad left";
    case Button::Right:
        return "D-pad right";
    case Button::L4:
        return "Upper left back button";
    case Button::R4:
        return "Upper right back button";
    case Button::L5:
        return "Lower left back button";
    case Button::R5:
        return "Lower right back button";
    case Button::Search:
        return "Search";
    case Button::Rotate:
        return "Rotate screen";
    case Button::QuickMenu:
        return "Quick settings button";
    case Button::None:
        break;
    }
    return {};
}

} // namespace opensu::gamepad
