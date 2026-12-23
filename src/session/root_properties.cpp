#include "root_properties.hpp"

#include <string>
#include <utility>
#include <variant>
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

    void tell(const Property& property) {
        if (const auto* text = std::get_if<std::string>(&property.value)) {
            gamescope_root_properties_set_text(stage.rootProperties(), property.name.c_str(),
                                               text->c_str());
            return;
        }
        std::vector<std::uint32_t> values = std::get<std::vector<std::uint32_t>>(property.value);
        wl_array array{.size = values.size() * sizeof(std::uint32_t),
                       .alloc = values.size() * sizeof(std::uint32_t),
                       .data = values.data()};
        gamescope_root_properties_set_cardinals(stage.rootProperties(), property.name.c_str(),
                                                &array);
    }

    WaylandLink stage;
    bool toldAll{false};
};

RootProperties::RootProperties(const display::GameDisplaySource& display, std::string_view purpose)
    : connection_{display, &display::GameDisplay::waylandDisplay, "to " + std::string{purpose}} {
}

RootProperties::~RootProperties() = default;

void RootProperties::setCardinal(std::string_view name, std::uint32_t value) {
    setCardinals(name, std::span{&value, 1});
}

void RootProperties::setCardinals(std::string_view name, std::span<const std::uint32_t> values) {
    set(name, std::vector<std::uint32_t>{values.begin(), values.end()});
}

void RootProperties::setText(std::string_view name, std::string_view value) {
    set(name, std::string{value});
}

void RootProperties::flush() {
    connection().stage.dispatch();
}

void RootProperties::set(std::string_view name, Value value) {
    Connection& told = connection();
    std::erase_if(set_, [name](const Property& property) {
        return property.name == name;
    });
    set_.push_back({.name = std::string{name}, .value = std::move(value)});
    told.tell(set_.back());
}

RootProperties::Connection& RootProperties::connection() {
    Connection& current = connection_.get();
    if (!std::exchange(current.toldAll, true)) {
        for (const Property& property : set_) {
            current.tell(property);
        }
    }
    return current;
}

} // namespace opensu::session
