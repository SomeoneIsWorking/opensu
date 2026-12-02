#include "forward_map.hpp"

namespace paintedwall::gamepad {

std::set<Button> ForwardMap::outputOf(Button button) const {
    const auto found = buttons.find(button);
    return found == buttons.end() ? std::set<Button>{button} : found->second;
}

bool ForwardMap::sends(Button button, Button out) const {
    const auto found = buttons.find(button);
    return found == buttons.end() ? button == out : found->second.contains(out);
}

std::vector<std::uint16_t> ForwardMap::keysOf(Button button) const {
    const auto found = keys.find(button);
    return found == keys.end() ? std::vector<std::uint16_t>{} : found->second;
}

} // namespace paintedwall::gamepad
