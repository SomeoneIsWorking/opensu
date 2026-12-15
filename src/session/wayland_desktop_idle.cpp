#include "wayland_desktop_idle.hpp"

#include <chrono>
#include <cstdint>

#include <wayland-client.h>

#include "ext-idle-notify-v1-client-protocol.h"
#include "lucent/log.h"

namespace opensu::session {

const ext_idle_notification_v1_listener WaylandDesktopIdle::listener{.idled = idled,
                                                                     .resumed = resumed};

WaylandDesktopIdle::WaylandDesktopIdle(const std::string& display)
    : link_{display, "to learn when the desktop is idle",
            WaylandLink::Seat | WaylandLink::IdleNotifier},
      notification_{ext_idle_notifier_v1_get_idle_notification(
          link_.idleNotifier(),
          static_cast<std::uint32_t>(
              std::chrono::duration_cast<std::chrono::milliseconds>(host::dimsAfter).count()),
          link_.seat())} {
    ext_idle_notification_v1_add_listener(notification_, &listener, this);
    link_.roundtrip();
}

WaylandDesktopIdle::~WaylandDesktopIdle() {
    ext_idle_notification_v1_destroy(notification_);
}

bool WaylandDesktopIdle::away() {
    if (link_.lost()) {
        if (!lostSaid_) {
            lostSaid_ = true;
            lucent::warn("idle", "the desktop's connection closed; openSU no longer rests");
        }
        return false;
    }
    link_.dispatch();
    return away_;
}

void WaylandDesktopIdle::idled(void* data, ext_idle_notification_v1* /*notification*/) {
    static_cast<WaylandDesktopIdle*>(data)->away_ = true;
    lucent::info("idle", "the desktop is idle");
}

void WaylandDesktopIdle::resumed(void* data, ext_idle_notification_v1* /*notification*/) {
    static_cast<WaylandDesktopIdle*>(data)->away_ = false;
    lucent::info("idle", "the desktop is in use again");
}

} // namespace opensu::session
