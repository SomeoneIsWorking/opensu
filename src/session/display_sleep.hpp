// display_sleep — turns the screens Gamescope drives off and on through the gamescope_control
// protocol's display_sleep: the panel's output is off, not black, while everything else runs.
#pragma once

#include <string>

#include "reconnecting.hpp"

namespace opensu::session {

class DisplaySleep {
  public:
    /// Connects to the Gamescope Wayland display `display`. Throws std::runtime_error when it
    /// cannot, or when that Gamescope cannot switch a screen.
    explicit DisplaySleep(const std::string& display);
    ~DisplaySleep();

    DisplaySleep(const DisplaySleep&) = delete;
    DisplaySleep& operator=(const DisplaySleep&) = delete;
    DisplaySleep(DisplaySleep&&) = delete;
    DisplaySleep& operator=(DisplaySleep&&) = delete;

    /// Turns every screen off, or on; false while the connection is lost.
    [[nodiscard]] bool set(bool off);

  private:
    struct Connection;
    Reconnecting<Connection> connection_;
};

} // namespace opensu::session
