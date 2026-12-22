#include "mouse_nudge.hpp"

#include <cmath>

namespace opensu::input {

MouseNudge NudgeSum::take() noexcept {
    const double dx = std::trunc(x_);
    const double dy = std::trunc(y_);
    x_ -= dx;
    y_ -= dy;
    return MouseNudge{static_cast<int>(dx), static_cast<int>(dy)};
}

} // namespace opensu::input
