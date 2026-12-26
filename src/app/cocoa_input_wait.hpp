// cocoa_input_wait — the loop's wait over a macOS game that gets its input through the shell: a
// mouse move or key reaches the shell only when the main thread takes it from Cocoa, so the wait
// ends its sleep for each one and has it taken, and the game gets it as it happens.
#pragma once

#include <chrono>
#include <functional>

namespace opensu::app {

/// Waits until `until` on the main thread, calling `take` for every event that comes, which takes
/// the waiting ones and says whether any is the shell's own; one that is ends the wait.
void awaitCocoaInput(std::chrono::steady_clock::time_point until,
                     const std::function<bool()>& take);

} // namespace opensu::app
