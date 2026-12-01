#include "nested_window_hiding.hpp"

#include "lucent/log.h"

namespace opensu::session {

NestedWindowHiding::NestedWindowHiding() : root_{"hide Gamescope's window"} {
}

void NestedWindowHiding::hide(bool hides) {
    const long value = hides ? 1 : 0;
    root_.setCardinal("GAMESCOPE_NESTED_HIDDEN", value);
    root_.flush();
    lucent::info("session", "GAMESCOPE_NESTED_HIDDEN {}: Gamescope's window {} on the desktop",
                 value, hides ? "hidden" : "shown");
}

} // namespace opensu::session
