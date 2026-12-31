#include "desktop_notices.hpp"

#include <cstdint>

#include <systemd/sd-bus.h>

#include "lucent/log.h"
#include "sd_bus.hpp"

namespace opensu::host {
namespace {

class SessionNotices final : public DesktopNotices {
  public:
    SessionNotices() : bus_{sdbus::openSession()} {
    }

    void tell(const std::string& title, const std::string& text) override {
        sd_bus_message* made = nullptr;
        int code = sd_bus_message_new_method_call(
            bus_.get(), &made, "org.freedesktop.Notifications", "/org/freedesktop/Notifications",
            "org.freedesktop.Notifications", "Notify");
        const sdbus::Message call{made};
        if (code >= 0) {
            // App name, no earlier one to replace, icon, title, text, no buttons, the desktop entry
            // it is of, and the desktop's own time to show it.
            code = sd_bus_message_append(call.get(), "susssasa{sv}i", OPENSU_DISPLAY_NAME,
                                         std::uint32_t{0}, "opensu", title.c_str(), text.c_str(), 0,
                                         1, "desktop-entry", "s", "opensu", -1);
        }
        if (code >= 0) {
            code = sd_bus_message_set_expect_reply(call.get(), 0);
        }
        if (code >= 0) {
            code = sd_bus_send(bus_.get(), call.get(), nullptr);
        }
        if (code >= 0) {
            code = sd_bus_flush(bus_.get());
        }
        // Nothing else reads this bus; what it sent is taken in without waiting.
        while (code >= 0 && sd_bus_process(bus_.get(), nullptr) > 0) {
        }
        if (code < 0) {
            lucent::warn("host", "cannot show a notification on the desktop: {}",
                         sdbus::BusError{}.text(code));
        }
    }

  private:
    sdbus::Bus bus_;
};

} // namespace

std::unique_ptr<DesktopNotices> makeDesktopNotices() {
    return std::make_unique<SessionNotices>();
}

} // namespace opensu::host
