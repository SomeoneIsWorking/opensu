// power — suspend, restart and shut down through systemd-logind (`systemctl`). One interface so
// tests and hidden runs use a backend that never touches the machine. Leaving for the desktop and
// back is `session_mode`.
#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "runner.hpp"

namespace opensu::host {

enum class PowerAction : std::uint8_t { Suspend, Restart, ShutDown };

/// The action's name for menus and messages ("Sleep", "Restart", "Shut down").
[[nodiscard]] inline const char* label(PowerAction action) noexcept {
    switch (action) {
    case PowerAction::Suspend:
        return "Sleep";
    case PowerAction::Restart:
        return "Restart";
    case PowerAction::ShutDown:
        return "Shut down";
    }
    return "";
}

class Power {
  public:
    virtual ~Power() = default;

    /// Asks the system to do `action`. Empty when it accepted, else why it refused.
    virtual std::string perform(PowerAction action) = 0;
    /// Whether any program holds a block on sleep now, which logind may not apply to a request by
    /// the user who holds it. False when it cannot be read.
    [[nodiscard]] virtual bool sleepBlocked() = 0;
};

/// `systemctl suspend|reboot|poweroff`, which logind authorises for the active session, and
/// logind's `BlockInhibited`.
[[nodiscard]] std::unique_ptr<Power> makeLogindPower(Runner run);

/// A backend that refuses every action with `reason`; for hidden runs.
[[nodiscard]] std::unique_ptr<Power> makeRefusingPower(std::string reason);

} // namespace opensu::host
