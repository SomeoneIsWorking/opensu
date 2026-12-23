#include "steam_window_hiding.hpp"

#include <cstdint>

#include "lucent/log.h"

namespace opensu::session {

SteamWindowHiding::SteamWindowHiding(const display::GameDisplaySource& display)
    : root_{display, "hide Steam's windows"} {
}

void SteamWindowHiding::hide(bool hides) {
    const std::uint32_t value = hides ? 1 : 0;
    root_.setCardinal("GAMESCOPE_HIDE_STEAM_CLIENT", value);
    root_.flush();
    lucent::info("session", "GAMESCOPE_HIDE_STEAM_CLIENT {}: Steam's windows {} in Gamescope",
                 value, hides ? "hidden" : "shown");
}

void SteamWindowHiding::service() {
    root_.flush();
}

} // namespace opensu::session
