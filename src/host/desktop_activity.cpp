#include "desktop_activity.hpp"

#include <stdexcept>

#include <systemd/sd-bus.h>

#include "lucent/log.h"
#include "sd_bus.hpp"

namespace opensu::host {

void DesktopActivity::follow(std::uint64_t padInputs, Clock::time_point now) {
    if (padInputs == toldInputs_ || (toldAt_ && now - *toldAt_ < tellEvery)) {
        return;
    }
    toldInputs_ = padInputs;
    toldAt_ = now;
    tell();
}

namespace {

sdbus::Bus openSessionBus() {
    sd_bus* opened = nullptr;
    if (const int code = sd_bus_open_user(&opened); code < 0) {
        throw std::runtime_error{"no session bus: " + sdbus::BusError{}.text(code)};
    }
    sdbus::Bus bus{opened};
    // The handshake is finished now: sd-bus closes one left unfinished past its timeout.
    const char* name = nullptr;
    if (const int code = sd_bus_get_unique_name(bus.get(), &name); code < 0) {
        throw std::runtime_error{"no session bus: " + sdbus::BusError{}.text(code)};
    }
    return bus;
}

class ScreenSaverActivity final : public DesktopActivity {
  public:
    ScreenSaverActivity() : bus_{openSessionBus()} {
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
