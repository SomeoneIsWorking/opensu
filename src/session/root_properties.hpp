// root_properties — sets properties on the root window of a Gamescope fork's Xwayland, which is how
// Painted Wall asks the fork for things (GAMESCOPE_HIDE_STEAM_CLIENT, the GAMESCOPE_FRAMEGEN_*
// atoms, GAMESCOPE_COLOR_NIGHT_MODE), through the fork's gamescope_root_properties Wayland
// protocol. One connection per owner; `flush` sends what was set.
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "reconnecting.hpp"

namespace paintedwall::session {

class RootProperties {
  public:
    /// Connects to the Gamescope Wayland display `display`; `purpose` completes the error's "cannot
    /// open the Wayland display ... to ...". Throws std::runtime_error when it cannot.
    RootProperties(const std::string& display, std::string_view purpose);
    ~RootProperties();

    RootProperties(const RootProperties&) = delete;
    RootProperties& operator=(const RootProperties&) = delete;
    RootProperties(RootProperties&&) = delete;
    RootProperties& operator=(RootProperties&&) = delete;

    /// Sets `name` to one CARDINAL.
    void setCardinal(std::string_view name, std::uint32_t value);
    /// Sets `name` to a CARDINAL array.
    void setCardinals(std::string_view name, std::span<const std::uint32_t> values);
    /// Sets `name` to UTF8_STRING `value`.
    void setText(std::string_view name, std::string_view value);
    /// Sends what was set.
    void flush();

  private:
    struct Connection;
    Reconnecting<Connection> connection_;
};

} // namespace paintedwall::session
