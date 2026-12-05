#include "stage_wayland.hpp"

#include <cstring>
#include <stdexcept>

#include <poll.h>
#include <wayland-client.h>

#include "gamescope-windows-client-protocol.h"

namespace paintedwall::session {
const wl_registry_listener StageWayland::registryListener{.global = global,
                                                          .global_remove = globalRemove};

StageWayland::StageWayland(const std::string& display, std::string_view purpose,
                           std::uint8_t globals)
    : display_{wl_display_connect(display.c_str())}, wanted_{globals} {
    if (display_ == nullptr) {
        throw std::runtime_error{"cannot open the Wayland display " + display + " " +
                                 std::string{purpose}};
    }
    registry_ = wl_display_get_registry(display_);
    wl_registry_add_listener(registry_, &registryListener, this);
    const bool connected = wl_display_roundtrip(display_) >= 0;
    const bool offered = ((wanted_ & Windows) == 0 || windows_ != nullptr) &&
                         ((wanted_ & RootProperties) == 0 || rootProperties_ != nullptr) &&
                         ((wanted_ & Seat) == 0 || seat_ != nullptr);
    if (!connected || !offered) {
        close();
        throw std::runtime_error{"the Wayland display " + display +
                                 (connected ? " lacks a global Painted Wall needs" : " closed")};
    }
}

StageWayland::~StageWayland() {
    close();
}

void StageWayland::close() noexcept {
    if (windows_ != nullptr) {
        gamescope_windows_destroy(windows_);
    }
    if (rootProperties_ != nullptr) {
        gamescope_root_properties_destroy(rootProperties_);
    }
    if (seat_ != nullptr) {
        wl_seat_destroy(seat_);
    }
    if (registry_ != nullptr) {
        wl_registry_destroy(registry_);
    }
    wl_display_disconnect(display_);
}

bool StageWayland::lost() const noexcept {
    return wl_display_get_error(display_) != 0;
}

void StageWayland::dispatch() {
    if (lost()) {
        return;
    }
    while (wl_display_prepare_read(display_) != 0) {
        wl_display_dispatch_pending(display_);
    }
    wl_display_flush(display_);
    pollfd ready{wl_display_get_fd(display_), POLLIN, 0};
    if (::poll(&ready, 1, 0) > 0) {
        wl_display_read_events(display_);
    } else {
        wl_display_cancel_read(display_);
    }
    wl_display_dispatch_pending(display_);
}

void StageWayland::roundtrip() {
    if (!lost()) {
        wl_display_roundtrip(display_);
    }
}

void StageWayland::global(void* data, wl_registry* registry, std::uint32_t name,
                          const char* interface, std::uint32_t version) {
    auto* self = static_cast<StageWayland*>(data);
    // Version 2 brings the focused window's size and the cursor's emptiness.
    if ((self->wanted_ & Windows) != 0 && self->windows_ == nullptr && version >= 2 &&
        std::strcmp(interface, gamescope_windows_interface.name) == 0) {
        self->windows_ = static_cast<gamescope_windows*>(
            wl_registry_bind(registry, name, &gamescope_windows_interface, 2));
    } else if ((self->wanted_ & RootProperties) != 0 && self->rootProperties_ == nullptr &&
               std::strcmp(interface, gamescope_root_properties_interface.name) == 0) {
        self->rootProperties_ = static_cast<gamescope_root_properties*>(
            wl_registry_bind(registry, name, &gamescope_root_properties_interface, 1));
    } else if ((self->wanted_ & Seat) != 0 && self->seat_ == nullptr &&
               std::strcmp(interface, wl_seat_interface.name) == 0) {
        self->seat_ =
            static_cast<wl_seat*>(wl_registry_bind(registry, name, &wl_seat_interface, 1));
    }
}

void StageWayland::globalRemove(void* /*data*/, wl_registry* /*registry*/, std::uint32_t /*name*/) {
}

} // namespace paintedwall::session
