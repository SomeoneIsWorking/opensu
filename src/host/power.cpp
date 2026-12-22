#include "power.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>

namespace opensu::host {
namespace {

const char* verb(PowerAction action) noexcept {
    switch (action) {
    case PowerAction::Suspend:
        return "suspend";
    case PowerAction::Restart:
        return "reboot";
    case PowerAction::ShutDown:
        return "poweroff";
    }
    return "";
}

/// Whether `property`, busctl's `s "sleep:idle"`, names sleep; `handle-suspend-key` and its like
/// block a key, not sleep.
bool listsSleep(std::string_view property) {
    const std::size_t open = property.find('"');
    const std::size_t close = property.rfind('"');
    if (open == close) {
        return false;
    }
    const std::string_view what = property.substr(open + 1, close - open - 1);
    return std::ranges::any_of(std::views::split(what, ':'), [](const auto& part) {
        return std::string_view{part.begin(), part.end()} == "sleep";
    });
}

class LogindPower final : public Power {
  public:
    explicit LogindPower(Runner run) : run_{std::move(run)} {
    }

    std::string perform(PowerAction action) override {
        return refusalOf("systemctl", run_("systemctl", {verb(action)}), verb(action));
    }

    bool sleepBlocked() override {
        const std::optional<launch::Captured> read =
            run_("busctl", {"get-property", "org.freedesktop.login1", "/org/freedesktop/login1",
                            "org.freedesktop.login1.Manager", "BlockInhibited"});
        return read && read->status == 0 && listsSleep(read->output);
    }

  private:
    Runner run_;
};

class RefusingPower final : public Power {
  public:
    explicit RefusingPower(std::string reason) : reason_{std::move(reason)} {
    }

    std::string perform(PowerAction) override {
        return reason_;
    }

    bool sleepBlocked() override {
        return false;
    }

  private:
    std::string reason_;
};

} // namespace

std::unique_ptr<Power> makeLogindPower(Runner run) {
    return std::make_unique<LogindPower>(std::move(run));
}

std::unique_ptr<Power> makeRefusingPower(std::string reason) {
    return std::make_unique<RefusingPower>(std::move(reason));
}

} // namespace opensu::host
