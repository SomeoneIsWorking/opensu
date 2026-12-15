// wayland_desktop_idle — the desktop's idle state from its compositor (ext-idle-notify-v1), on a
// Wayland connection of its own.
#pragma once

#include <string>

#include "host/desktop_idle.hpp"
#include "wayland_link.hpp"

struct ext_idle_notification_v1;
struct ext_idle_notification_v1_listener;

namespace opensu::session {

class WaylandDesktopIdle final : public host::DesktopIdle {
  public:
    /// Asks the compositor of the Wayland display `display` to say when nobody has touched the
    /// machine for `host::dimsAfter`. Throws std::runtime_error when it offers no idle notifier.
    explicit WaylandDesktopIdle(const std::string& display);
    ~WaylandDesktopIdle() override;
    WaylandDesktopIdle(const WaylandDesktopIdle&) = delete;
    WaylandDesktopIdle& operator=(const WaylandDesktopIdle&) = delete;
    WaylandDesktopIdle(WaylandDesktopIdle&&) = delete;
    WaylandDesktopIdle& operator=(WaylandDesktopIdle&&) = delete;

    [[nodiscard]] bool away() override;

  private:
    static void idled(void* data, ext_idle_notification_v1* notification);
    static void resumed(void* data, ext_idle_notification_v1* notification);
    static const ext_idle_notification_v1_listener listener;

    WaylandLink link_;
    ext_idle_notification_v1* notification_;
    bool away_{false};
    /// The connection closed and it was said once; the player counts as present from then on.
    bool lostSaid_{false};
};

} // namespace opensu::session
