#include "wayland_link.hpp"

#include <cstring>
#include <stdexcept>

#include <poll.h>
#include <wayland-client.h>

#include "ext-idle-notify-v1-client-protocol.h"
#include "gamescope-control-client-protocol.h"
#include "gamescope-input-method-client-protocol.h"
#include "gamescope-windows-client-protocol.h"

namespace opensu::session {
const wl_registry_listener WaylandLink::registryListener{.global = global,
                                                         .global_remove = globalRemove};

WaylandLink::WaylandLink(const std::string& display, std::string_view purpose, std::uint8_t globals)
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
                         ((wanted_ & Control) == 0 || control_ != nullptr) &&
                         ((wanted_ & InputMethod) == 0 || inputMethod_ != nullptr) &&
                         ((wanted_ & Seat) == 0 || seat_ != nullptr) &&
                         ((wanted_ & IdleNotifier) == 0 || idleNotifier_ != nullptr);
    if (!connected || !offered) {
        close();
        throw std::runtime_error{
            "the Wayland display " + display +
            (connected ? " lacks a global " OPENSU_DISPLAY_NAME " needs" : " closed")};
    }
}

WaylandLink::~WaylandLink() {
    close();
}

void WaylandLink::close() noexcept {
    if (windows_ != nullptr) {
        gamescope_windows_destroy(windows_);
    }
    if (rootProperties_ != nullptr) {
        gamescope_root_properties_destroy(rootProperties_);
    }
    if (control_ != nullptr) {
        gamescope_control_destroy(control_);
    }
    if (inputMethod_ != nullptr) {
        gamescope_input_method_manager_destroy(inputMethod_);
    }
    if (idleNotifier_ != nullptr) {
        ext_idle_notifier_v1_destroy(idleNotifier_);
    }
    if (seat_ != nullptr) {
        wl_seat_destroy(seat_);
    }
    if (registry_ != nullptr) {
        wl_registry_destroy(registry_);
    }
    wl_display_disconnect(display_);
}

bool WaylandLink::lost() const noexcept {
    return wl_display_get_error(display_) != 0;
}

void WaylandLink::dispatch() {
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

void WaylandLink::roundtrip() {
    if (!lost()) {
        wl_display_roundtrip(display_);
    }
}

void WaylandLink::global(void* data, wl_registry* registry, std::uint32_t name,
                         const char* interface, std::uint32_t version) {
    auto* self = static_cast<WaylandLink*>(data);
    // The titles came last.
    if ((self->wanted_ & Windows) != 0 && self->windows_ == nullptr &&
        version >= GAMESCOPE_WINDOWS_TITLE_SINCE_VERSION &&
        std::strcmp(interface, gamescope_windows_interface.name) == 0) {
        self->windows_ = static_cast<gamescope_windows*>(wl_registry_bind(
            registry, name, &gamescope_windows_interface, GAMESCOPE_WINDOWS_TITLE_SINCE_VERSION));
    } else if ((self->wanted_ & RootProperties) != 0 && self->rootProperties_ == nullptr &&
               std::strcmp(interface, gamescope_root_properties_interface.name) == 0) {
        self->rootProperties_ = static_cast<gamescope_root_properties*>(
            wl_registry_bind(registry, name, &gamescope_root_properties_interface, 1));
    } else if ((self->wanted_ & Control) != 0 && self->control_ == nullptr &&
               version >= GAMESCOPE_CONTROL_DISPLAY_SLEEP_SINCE_VERSION &&
               std::strcmp(interface, gamescope_control_interface.name) == 0) {
        self->control_ = static_cast<gamescope_control*>(
            wl_registry_bind(registry, name, &gamescope_control_interface,
                             GAMESCOPE_CONTROL_DISPLAY_SLEEP_SINCE_VERSION));
    } else if ((self->wanted_ & InputMethod) != 0 && self->inputMethod_ == nullptr &&
               std::strcmp(interface, gamescope_input_method_manager_interface.name) == 0) {
        self->inputMethod_ = static_cast<gamescope_input_method_manager*>(
            wl_registry_bind(registry, name, &gamescope_input_method_manager_interface, 1));
    } else if ((self->wanted_ & Seat) != 0 && self->seat_ == nullptr &&
               std::strcmp(interface, wl_seat_interface.name) == 0) {
        self->seat_ =
            static_cast<wl_seat*>(wl_registry_bind(registry, name, &wl_seat_interface, 1));
    } else if ((self->wanted_ & IdleNotifier) != 0 && self->idleNotifier_ == nullptr &&
               std::strcmp(interface, ext_idle_notifier_v1_interface.name) == 0) {
        self->idleNotifier_ = static_cast<ext_idle_notifier_v1*>(
            wl_registry_bind(registry, name, &ext_idle_notifier_v1_interface, 1));
    }
}

void WaylandLink::globalRemove(void* /*data*/, wl_registry* /*registry*/, std::uint32_t /*name*/) {
}

} // namespace opensu::session
