#include "logind_block.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <systemd/sd-bus.h>

#include <utility>

#include "lucent/log.h"
#include "sd_bus.hpp"

namespace opensu::host {
namespace {

struct Words {
    /// What logind's `Inhibit` calls it.
    const char* what;
    const char* held;
    const char* refused;
    const char* over;
};

constexpr Words wordsOf(Blocked what) noexcept {
    switch (what) {
    case Blocked::Sleep:
        break;
    case Blocked::PowerButton:
        return {.what = "handle-power-key",
                .held = "the power button is openSU's",
                .refused = "cannot take the power button",
                .over = "the power button is the system's again"};
    }
    return {.what = "sleep",
            .held = "the machine stays awake",
            .refused = "cannot keep the machine awake",
            .over = "the machine may sleep again"};
}

class UnblockedPower final : public Power {
  public:
    UnblockedPower(std::unique_ptr<Power> inner, Block& own) : inner_{std::move(inner)}, own_{own} {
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
    Block& own_;
};

} // namespace

std::unique_ptr<Power> withoutOwnBlock(std::unique_ptr<Power> inner, Block& own) {
    return std::make_unique<UnblockedPower>(std::move(inner), own);
}

LogindBlock::~LogindBlock() {
    release();
}

void LogindBlock::release() noexcept {
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

void LogindBlock::hold(bool wanted, const std::string& why) {
    if (wanted == wanted_) {
        return;
    }
    wanted_ = wanted;
    const Words words = wordsOf(what_);
    if (!wanted) {
        release();
        lucent::info("power", "{}", words.over);
        return;
    }
    sd_bus* opened = nullptr;
    if (const int code = sd_bus_open_system(&opened); code < 0) {
        lucent::warn("power", "{}: no system bus: {}", words.refused, sdbus::BusError{}.text(code));
        return;
    }
    const sdbus::Bus bus{opened};
    sdbus::BusError error;
    sd_bus_message* reply = nullptr;
    const int code =
        sd_bus_call_method(bus.get(), "org.freedesktop.login1", "/org/freedesktop/login1",
                           "org.freedesktop.login1.Manager", "Inhibit", error.get(), &reply, "ssss",
                           words.what, OPENSU_DISPLAY_NAME, why.c_str(), "block");
    const sdbus::Message answer{reply};
    int fd = -1;
    if (code < 0 || sd_bus_message_read(reply, "h", &fd) < 0) {
        lucent::warn("power", "{}: {}", words.refused, error.text(code));
        return;
    }
    // The descriptor belongs to the reply; the block lasts as long as a copy is open.
    fd_ = ::fcntl(fd, F_DUPFD_CLOEXEC, 3);
    if (fd_ < 0) {
        lucent::warn("power", "{}: the block's descriptor cannot be kept", words.refused);
        return;
    }
    lucent::info("power", "{}: {}", words.held, why);
}

} // namespace opensu::host
