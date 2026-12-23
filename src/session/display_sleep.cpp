#include "display_sleep.hpp"

#include <cstdint>

#include "gamescope-control-client-protocol.h"
#include "wayland_link.hpp"

namespace opensu::session {

struct DisplaySleep::Connection {
    Connection(const std::string& name, std::string_view purpose)
        : stage{name, purpose, WaylandLink::Control} {
    }

    [[nodiscard]] bool lost() const noexcept {
        return stage.lost();
    }

    WaylandLink stage;
};

DisplaySleep::DisplaySleep(const display::GameDisplaySource& display)
    : connection_{display, &display::GameDisplay::waylandDisplay, "to turn the screen off"} {
}

DisplaySleep::~DisplaySleep() = default;

bool DisplaySleep::set(bool off) {
    constexpr std::uint32_t everyScreen = GAMESCOPE_CONTROL_DISPLAY_TYPE_FLAGS_INTERNAL_DISPLAY |
                                          GAMESCOPE_CONTROL_DISPLAY_TYPE_FLAGS_EXTERNAL_DISPLAY;
    Connection& connection = connection_.get();
    gamescope_control_display_sleep(connection.stage.control(), everyScreen,
                                    off ? GAMESCOPE_CONTROL_DISPLAY_SLEEP_FLAGS_SLEEP
                                        : GAMESCOPE_CONTROL_DISPLAY_SLEEP_FLAGS_WAKE);
    connection.stage.roundtrip();
    return !connection.lost();
}

} // namespace opensu::session
