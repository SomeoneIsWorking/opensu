#include "root_properties.hpp"

#include "x_display.hpp"

#include <stdexcept>
#include <string>
#include <vector>

#include <X11/Xatom.h>
#include <X11/Xlib.h>

namespace paintedwall::session {

struct RootProperties::Connection {
    Connection(const std::string& name, std::string_view purpose)
        : owner{name, purpose}, display{owner.get()} {
    }

    [[nodiscard]] bool lost() const noexcept {
        return owner.lost();
    }

    XDisplay owner;
    Display* display;

    [[nodiscard]] Atom atom(std::string_view name) const {
        return XInternAtom(display, std::string{name}.c_str(), False);
    }
};

RootProperties::RootProperties(const std::string& display, std::string_view purpose)
    : connection_{display, "to " + std::string{purpose}} {
}

RootProperties::~RootProperties() = default;

void RootProperties::setCardinal(std::string_view name, long value) {
    Connection& connection = connection_.get();
    // Format-32 property data is an array of long, whatever its width.
    XChangeProperty(connection.display, DefaultRootWindow(connection.display),
                    connection.atom(name), XA_CARDINAL, 32, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(&value), 1);
}

void RootProperties::setCardinals(std::string_view name, std::span<const std::uint32_t> values) {
    Connection& connection = connection_.get();
    const std::vector<long> data(values.begin(), values.end());
    XChangeProperty(connection.display, DefaultRootWindow(connection.display),
                    connection.atom(name), XA_CARDINAL, 32, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(data.data()),
                    static_cast<int>(data.size()));
}

void RootProperties::setText(std::string_view name, std::string_view value) {
    Connection& connection = connection_.get();
    XChangeProperty(connection.display, DefaultRootWindow(connection.display),
                    connection.atom(name), connection.atom("UTF8_STRING"), 8, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(value.data()),
                    static_cast<int>(value.size()));
}

void RootProperties::flush() {
    Connection& connection = connection_.get();
    XFlush(connection.display);
}

} // namespace paintedwall::session
