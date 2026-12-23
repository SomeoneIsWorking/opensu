#include "root_properties.hpp"

#include <string>
#include <vector>

#include <wayland-client.h>

#include "gamescope-windows-client-protocol.h"
#include "wayland_link.hpp"

namespace opensu::session {

struct RootProperties::Connection {
    Connection(const std::string& name, std::string_view purpose)
        : stage{name, purpose, WaylandLink::RootProperties} {
    }

    [[nodiscard]] bool lost() const noexcept {
        return stage.lost();
    }

    WaylandLink stage;
};

RootProperties::RootProperties(const display::GameDisplaySource& display, std::string_view purpose)
    : connection_{display, &display::GameDisplay::waylandDisplay, "to " + std::string{purpose}} {
}

RootProperties::~RootProperties() = default;

void RootProperties::setCardinal(std::string_view name, std::uint32_t value) {
    setCardinals(name, std::span{&value, 1});
}

void RootProperties::setCardinals(std::string_view name, std::span<const std::uint32_t> values) {
    Connection& connection = connection_.get();
    std::vector<std::uint32_t> copy{values.begin(), values.end()};
    wl_array array{.size = copy.size() * sizeof(std::uint32_t),
                   .alloc = copy.size() * sizeof(std::uint32_t),
                   .data = copy.data()};
    gamescope_root_properties_set_cardinals(connection.stage.rootProperties(),
                                            std::string{name}.c_str(), &array);
}

void RootProperties::setText(std::string_view name, std::string_view value) {
    Connection& connection = connection_.get();
    gamescope_root_properties_set_text(connection.stage.rootProperties(), std::string{name}.c_str(),
                                       std::string{value}.c_str());
}

void RootProperties::flush() {
    connection_.get().stage.dispatch();
}

} // namespace opensu::session
