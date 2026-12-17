// top_bar_clock — the shell's clock and date, set again on each minute boundary as iiSU's k42
// re-renders its clock, with the battery read on the same tick and whenever a power supply
// changes (a charger plugged in or out).
#pragma once

#include <chrono>

#include "device/battery.hpp"
#include "device/power_events.hpp"
#include "ui/shell.hpp"

namespace opensu::app {

class TopBarClock {
  public:
    using Clock = std::chrono::steady_clock;

    /// Writes into `shell`; `hour24` is the clock's format, `battery` reads the level it sets.
    TopBarClock(ui::Shell& shell, bool hour24, device::BatteryReader battery)
        : shell_{shell}, hour24_{hour24}, battery_{battery} {
    }

    /// Sets the clock and the battery on the first call, once each minute has turned, and the
    /// battery again when a power supply changed.
    void service(Clock::time_point now);

  private:
    ui::Shell& shell_;
    bool hour24_;
    device::BatteryReader battery_;
    device::PowerEvents power_;
    /// When the clock next changes, on the minute boundary.
    Clock::time_point next_{};
};

} // namespace opensu::app
