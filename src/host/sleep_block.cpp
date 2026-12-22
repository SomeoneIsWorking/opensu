#include "sleep_block.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <systemd/sd-bus.h>

#include <utility>

#include "lucent/log.h"
#include "sd_bus.hpp"

namespace opensu::host {
namespace {

class UnblockedPower final : public Power {
  public:
    UnblockedPower(std::unique_ptr<Power> inner, SleepBlock& own)
        : inner_{std::move(inner)}, own_{own} {
    }

    std::string perform(PowerAction action) override {
        if (action == PowerAction::Suspend) {
            own_.hold(false, {});
        }
        return inner_->perform(action);
    }
    bool sleepBlocked() override {
        return inner_->sleepBlocked();
    }

  private:
    std::unique_ptr<Power> inner_;
    SleepBlock& own_;
};

} // namespace

std::unique_ptr<Power> withoutOwnBlock(std::unique_ptr<Power> inner, SleepBlock& own) {
    return std::make_unique<UnblockedPower>(std::move(inner), own);
}

LogindSleepBlock::~LogindSleepBlock() {
    release();
}

void LogindSleepBlock::release() noexcept {
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

void LogindSleepBlock::hold(bool wanted, const std::string& why) {
    if (wanted == wanted_) {
        return;
    }
    wanted_ = wanted;
    if (!wanted) {
        release();
        lucent::info("power", "the machine may sleep again");
        return;
    }
    sd_bus* opened = nullptr;
    if (const int code = sd_bus_open_system(&opened); code < 0) {
        lucent::warn("power", "cannot keep the machine awake: no system bus: {}",
                     sdbus::BusError{}.text(code));
        return;
    }
    const sdbus::Bus bus{opened};
    sdbus::BusError error;
    sd_bus_message* reply = nullptr;
    const int code =
        sd_bus_call_method(bus.get(), "org.freedesktop.login1", "/org/freedesktop/login1",
                           "org.freedesktop.login1.Manager", "Inhibit", error.get(), &reply, "ssss",
                           "sleep", OPENSU_DISPLAY_NAME, why.c_str(), "block");
    const sdbus::Message answer{reply};
    int fd = -1;
    if (code < 0 || sd_bus_message_read(reply, "h", &fd) < 0) {
        lucent::warn("power", "cannot keep the machine awake: {}", error.text(code));
        return;
    }
    // The descriptor belongs to the reply; the block lasts as long as a copy is open.
    fd_ = ::fcntl(fd, F_DUPFD_CLOEXEC, 3);
    if (fd_ < 0) {
        lucent::warn("power",
                     "cannot keep the machine awake: the block's descriptor cannot be kept");
        return;
    }
    lucent::info("power", "the machine stays awake: {}", why);
}

} // namespace opensu::host
