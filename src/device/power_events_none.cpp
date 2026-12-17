#include "power_events.hpp"

namespace opensu::device {

PowerEvents::PowerEvents() = default;

PowerEvents::~PowerEvents() = default;

bool PowerEvents::changed() {
    return false;
}

} // namespace opensu::device
