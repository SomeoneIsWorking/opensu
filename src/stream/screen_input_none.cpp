#include <stdexcept>

#include "screen_input.hpp"

namespace opensu::stream {

struct ScreenInput::Devices {};

ScreenInput::ScreenInput(const display::GameDisplaySource& /*screen*/) {
    throw std::runtime_error{"this system cannot play keys and a pointer into a Gamescope"};
}

ScreenInput::~ScreenInput() = default;

void ScreenInput::keys(const wire::KeyState& /*state*/) {
}

void ScreenInput::mouse(const wire::MouseState& /*state*/) {
}

void ScreenInput::release() {
}

} // namespace opensu::stream
