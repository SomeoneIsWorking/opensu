#include "desktop_activity.hpp"

#include <systemd/sd-bus.h>

#include "lucent/log.h"
#include "sd_bus.hpp"

namespace opensu::host {

namespace {

class ScreenSaverActivity final : public DesktopActivity {
  public:
    ScreenSaverActivity() : bus_{sdbus::openSession()} {
    }

  private:
    void tell() override {
        sd_bus_message* made = nullptr;
        int code = sd_bus_message_new_method_call(
            bus_.get(), &made, "org.freedesktop.ScreenSaver", "/org/freedesktop/ScreenSaver",
            "org.freedesktop.ScreenSaver", "SimulateUserActivity");
        const sdbus::Message call{made};
        if (code >= 0) {
            code = sd_bus_message_set_expect_reply(call.get(), 0);
        }
        // A desktop without the service is not asked to start one.
        if (code >= 0) {
            code = sd_bus_message_set_auto_start(call.get(), 0);
        }
        if (code >= 0) {
            code = sd_bus_send(bus_.get(), call.get(), nullptr);
        }
        // The local bus takes it at once.
        if (code >= 0) {
            code = sd_bus_flush(bus_.get());
        }
        // Nothing else reads this bus; what it sent us is taken in without waiting.
        while (code >= 0 && sd_bus_process(bus_.get(), nullptr) > 0) {
        }
        if (code < 0 && !refusedSaid_) {
            refusedSaid_ = true;
            lucent::warn("idle", "cannot tell the desktop the player is there: {}",
                         sdbus::BusError{}.text(code));
        }
    }

    sdbus::Bus bus_;
    /// A refused call was said once; later ones stay quiet.
    bool refusedSaid_{false};
};

} // namespace

std::unique_ptr<DesktopActivity> makeScreenSaverActivity() {
    return std::make_unique<ScreenSaverActivity>();
}

} // namespace opensu::host
