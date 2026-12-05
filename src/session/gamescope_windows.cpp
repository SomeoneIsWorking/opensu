#include "gamescope_windows.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <span>
#include <stdexcept>

#include <poll.h>
#include <wayland-client.h>

#include "gamescope-windows-client-protocol.h"

namespace paintedwall::session {

struct GamescopeWindows::Connection {
    Connection(const std::string& name, std::string_view purpose)
        : display{wl_display_connect(name.c_str())} {
        if (display == nullptr) {
            throw std::runtime_error{"cannot open the Wayland display " + name + " " +
                                     std::string{purpose}};
        }
        registry = wl_display_get_registry(display);
        wl_registry_add_listener(registry, &registryListener, this);
        // The first round binds; the second brings what the bind sends.
        if (wl_display_roundtrip(display) < 0 || windows == nullptr ||
            wl_display_roundtrip(display) < 0) {
            const bool offered = windows != nullptr;
            close();
            throw std::runtime_error{offered ? "the Wayland display " + name + " closed"
                                             : "the Wayland display " + name +
                                                   " offers no gamescope_windows"};
        }
    }

    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    Connection(Connection&&) = delete;
    Connection& operator=(Connection&&) = delete;

    ~Connection() {
        close();
    }

    [[nodiscard]] bool lost() const noexcept {
        return wl_display_get_error(display) != 0;
    }

    /// Takes in whatever events have come, without waiting.
    void dispatch() {
        if (lost()) {
            return;
        }
        while (wl_display_prepare_read(display) != 0) {
            wl_display_dispatch_pending(display);
        }
        wl_display_flush(display);
        pollfd ready{wl_display_get_fd(display), POLLIN, 0};
        if (::poll(&ready, 1, 0) > 0) {
            wl_display_read_events(display);
        } else {
            wl_display_cancel_read(display);
        }
        wl_display_dispatch_pending(display);
    }

    wl_display* display;
    wl_registry* registry{nullptr};
    gamescope_windows* windows{nullptr};
    std::vector<FocusableWindow> focusable;
    std::uint64_t focused{0};
    bool changed{true};

  private:
    void close() noexcept {
        if (windows != nullptr) {
            gamescope_windows_destroy(windows);
        }
        if (registry != nullptr) {
            wl_registry_destroy(registry);
        }
        wl_display_disconnect(display);
    }

    static void global(void* data, wl_registry* registry, std::uint32_t name, const char* interface,
                       std::uint32_t /*version*/) {
        auto* self = static_cast<Connection*>(data);
        if (std::strcmp(interface, gamescope_windows_interface.name) != 0 ||
            self->windows != nullptr) {
            return;
        }
        self->windows = static_cast<gamescope_windows*>(
            wl_registry_bind(registry, name, &gamescope_windows_interface, 1));
        gamescope_windows_add_listener(self->windows, &windowsListener, self);
    }

    static void globalRemove(void* /*data*/, wl_registry* /*registry*/, std::uint32_t /*name*/) {
    }

    static void onFocusable(void* data, gamescope_windows* /*windows*/, wl_array* list) {
        auto* self = static_cast<Connection*>(data);
        const std::span<const std::uint32_t> values{static_cast<const std::uint32_t*>(list->data),
                                                    list->size / sizeof(std::uint32_t)};
        self->focusable = parseFocusable(values);
        self->changed = true;
    }

    static void onFocused(void* data, gamescope_windows* /*windows*/, std::uint32_t window) {
        auto* self = static_cast<Connection*>(data);
        self->focused = window;
        self->changed = true;
    }

    static constexpr wl_registry_listener registryListener{.global = global,
                                                           .global_remove = globalRemove};
    static constexpr gamescope_windows_listener windowsListener{.focusable = onFocusable,
                                                                .focused = onFocused};
};

GamescopeWindows::GamescopeWindows(const std::string& display)
    : connection_{display, "to watch Gamescope's windows"} {
}

GamescopeWindows::~GamescopeWindows() = default;

std::vector<launch::ProcessId> GamescopeWindows::owners() {
    Connection& connection = connection_.get();
    connection.dispatch();
    std::vector<launch::ProcessId> pids;
    pids.reserve(connection.focusable.size());
    for (const FocusableWindow& window : connection.focusable) {
        pids.push_back(window.pid);
    }
    return pids;
}

bool GamescopeWindows::anyOwnedBy(const std::vector<launch::ProcessId>& pids) {
    return std::ranges::any_of(owners(), [&pids](launch::ProcessId owner) {
        return std::ranges::find(pids, owner) != pids.end();
    });
}

std::optional<display::FocusedWindow> GamescopeWindows::takeChange() {
    Connection& connection = connection_.get();
    connection.dispatch();
    if (reported_ && !connection.changed) {
        return std::nullopt;
    }
    reported_ = true;
    connection.changed = false;
    return describeFocus(connection.focused, connection.focusable);
}

} // namespace paintedwall::session
