#include "nested_window_hiding.hpp"

#include "lucent/log.h"

namespace paintedwall::session {

NestedWindowHiding::NestedWindowHiding(const std::string& display)
    : root_{display, "hide Gamescope's window"} {
}

void NestedWindowHiding::hide(bool hides) {
    const long value = hides ? 1 : 0;
    root_.setCardinal("GAMESCOPE_NESTED_HIDDEN", value);
    root_.flush();
    lucent::info("session", "GAMESCOPE_NESTED_HIDDEN {}: Gamescope's window {} on the desktop",
                 value, hides ? "hidden" : "shown");
}

} // namespace paintedwall::session
