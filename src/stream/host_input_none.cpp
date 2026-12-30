#include <stdexcept>

#include "host_input.hpp"

namespace opensu::stream {

class HostInput::Devices {};

HostInput::HostInput(const std::optional<display::GameDisplaySource>& /*screen*/,
                     const std::shared_ptr<gamepad::VirtualPad>& /*seat*/, bool /*lent*/,
                     GuestPads /*pads*/) {
    throw std::runtime_error{"this system cannot play a remote player's input into a game"};
}

HostInput::~HostInput() = default;

void HostInput::pad(const wire::PadState& /*state*/) {
}

void HostInput::motion(const wire::PadMotion& /*motion*/) {
}

void HostInput::keys(const wire::KeyState& /*state*/) {
}

void HostInput::mouse(const wire::MouseState& /*state*/) {
}

void HostInput::rest() {
}

void HostInput::mapping(const wire::PadMapping& /*mapping*/) {
}

std::vector<gamepad::Rumble> HostInput::takeRumble() {
    return {};
}

std::string HostInput::padNode() const {
    return {};
}

std::shared_ptr<gamepad::VirtualPad> HostInput::seat() {
    return nullptr;
}

} // namespace opensu::stream
