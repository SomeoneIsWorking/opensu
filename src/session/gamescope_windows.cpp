#include "gamescope_windows.hpp"

#include "x_display.hpp"

#include <algorithm>
#include <climits>
#include <span>
#include <stdexcept>

#include <X11/Xatom.h>
#include <X11/Xlib.h>

namespace paintedwall::session {

struct GamescopeWindows::Connection {
    Connection(const std::string& name, std::string_view purpose)
        : owner{name, purpose}, display{owner.get()},
          focusable{XInternAtom(display, "GAMESCOPE_FOCUSABLE_WINDOWS", False)},
          focused{XInternAtom(display, "GAMESCOPE_FOCUSED_WINDOW", False)} {
    }

    [[nodiscard]] bool lost() const noexcept {
        return owner.lost();
    }

    XDisplay owner;
    Display* display;
    Atom focusable;
    Atom focused;
    /// Whether the root's property changes are selected on this connection.
    bool watching{false};

    /// The root's CARDINAL property, as longs: format-32 data is an array of long, whatever its
    /// width.
    [[nodiscard]] std::vector<long> cardinals(Atom property) const {
        Atom type = None;
        int format = 0;
        unsigned long count = 0;
        unsigned long remaining = 0;
        unsigned char* data = nullptr;
        const int status =
            XGetWindowProperty(display, DefaultRootWindow(display), property, 0, LONG_MAX, False,
                               XA_CARDINAL, &type, &format, &count, &remaining, &data);
        std::vector<long> values;
        if (status == Success && data != nullptr && format == 32) {
            const std::span<const long> read{reinterpret_cast<const long*>(data), count};
            values.assign(read.begin(), read.end());
        }
        if (data != nullptr) {
            XFree(data);
        }
        return values;
    }
};

GamescopeWindows::GamescopeWindows(const std::string& display)
    : connection_{display, "to watch Gamescope's windows"} {
}

GamescopeWindows::~GamescopeWindows() = default;

std::vector<FocusableWindow> GamescopeWindows::focusable() {
    Connection& connection = connection_.get();
    return parseFocusable(connection.cardinals(connection.focusable));
}

std::vector<launch::ProcessId> GamescopeWindows::owners() {
    std::vector<launch::ProcessId> pids;
    for (const FocusableWindow& window : focusable()) {
        pids.push_back(window.pid);
    }
    return pids;
}

bool GamescopeWindows::anyOwnedBy(const std::vector<launch::ProcessId>& pids) {
    return std::ranges::any_of(owners(), [&pids](launch::ProcessId owner) {
        return std::ranges::find(pids, owner) != pids.end();
    });
}

display::FocusedWindow GamescopeWindows::focused() {
    Connection& connection = connection_.get();
    const std::vector<long> window = connection.cardinals(connection.focused);
    return describeFocus(window.empty() ? 0 : static_cast<std::uint64_t>(window.front()),
                         focusable());
}

std::optional<display::FocusedWindow> GamescopeWindows::takeChange() {
    Connection& connection = connection_.get();
    Display* display = connection.display;
    if (!connection.watching) {
        XSelectInput(display, DefaultRootWindow(display), PropertyChangeMask);
        connection.watching = true;
        return focused();
    }
    bool changed = false;
    while (XPending(display) > 0) {
        XEvent event{};
        XNextEvent(display, &event);
        if (event.type == PropertyNotify && (event.xproperty.atom == connection.focused ||
                                             event.xproperty.atom == connection.focusable)) {
            changed = true;
        }
    }
    if (!changed) {
        return std::nullopt;
    }
    return focused();
}

} // namespace paintedwall::session
