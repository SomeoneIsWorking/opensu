// desktop_notices — a notification on the desktop, where openSU's window may be put away or behind
// others: `org.freedesktop.Notifications` on Linux.
#pragma once

#include <memory>
#include <string>

namespace opensu::host {

class DesktopNotices {
  public:
    DesktopNotices() = default;
    virtual ~DesktopNotices() = default;
    DesktopNotices(const DesktopNotices&) = delete;
    DesktopNotices& operator=(const DesktopNotices&) = delete;
    DesktopNotices(DesktopNotices&&) = delete;
    DesktopNotices& operator=(DesktopNotices&&) = delete;

    /// Shows `text` under `title` without waiting for an answer.
    virtual void tell(const std::string& title, const std::string& text) = 0;
};

/// The session bus's notification service. Throws std::runtime_error without a session bus.
[[nodiscard]] std::unique_ptr<DesktopNotices> makeDesktopNotices();

} // namespace opensu::host
