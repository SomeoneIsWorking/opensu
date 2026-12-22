// no_graphics — what the player is told when the GPU does not start, without drawing it.
#pragma once

#include <string>

namespace opensu::app {

/// Says that openSU could not start its graphics and `reason`: a system page on Android, a message
/// box on a desktop, which waits until it is closed.
void sayNoGraphics(const std::string& reason);

} // namespace opensu::app
