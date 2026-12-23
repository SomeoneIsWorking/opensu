// root_properties — sets properties on the root window of a Gamescope fork's Xwayland, which is how
// openSU asks the fork for things (GAMESCOPE_HIDE_STEAM_CLIENT, the GAMESCOPE_FRAMEGEN_*
// atoms, GAMESCOPE_COLOR_NIGHT_MODE), through the fork's gamescope_root_properties Wayland
// protocol. One connection per owner; `flush` sends what was set. A Gamescope that restarted has
// forgotten it all, so what was last set is kept and set again there.
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "reconnecting.hpp"

namespace opensu::session {

class RootProperties {
  public:
    /// Connects to the Gamescope `display`; `purpose` completes the error's "cannot
    /// open the Wayland display ... to ...". Throws std::runtime_error when it cannot.
    RootProperties(const display::GameDisplaySource& display, std::string_view purpose);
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
    /// Sends what was set, and all of it again to a Gamescope that came back: called each turn of
    /// the loop by an owner of the stage's properties.
    void flush();

  private:
    struct Connection;
    using Value = std::variant<std::vector<std::uint32_t>, std::string>;
    struct Property {
        std::string name;
        Value value;
    };

    void set(std::string_view name, Value value);
    /// The connection, one just opened again given all of `set_` first.
    [[nodiscard]] Connection& connection();

    /// The last value of each property, in the order they were last set: some start what the ones
    /// before them describe.
    std::vector<Property> set_;
    Reconnecting<Connection> connection_;
};

} // namespace opensu::session
