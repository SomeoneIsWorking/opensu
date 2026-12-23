// machine_status — what the top bar and Quick settings say of the machine, each value to watch: the
// clock and date, set again on each minute boundary as iiSU's k42 re-renders its clock, and its own
// battery and the kernel's word on Wi-Fi, read on the same tick and whenever a power supply changes
// (a charger plugged in or out). One thread only: the loop's.
#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <utility>

#include "device/battery.hpp"
#include "device/power_events.hpp"
#include "device/wifi.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

class MachineStatus {
  public:
    using Clock = std::chrono::steady_clock;

    /// `hour24` is the clock's format.
    MachineStatus(bool hour24, device::BatteryReader battery, device::WifiReader wifi)
        : hour24_{hour24}, batteryReader_{battery}, wifiReader_{std::move(wifi)} {
    }

    /// The time as the player reads it.
    [[nodiscard]] const observe::Observable<std::string>& clock() const noexcept {
        return clock_;
    }
    [[nodiscard]] const observe::Observable<std::string>& date() const noexcept {
        return date_;
    }
    /// Nothing on a machine without a battery.
    [[nodiscard]] const observe::Observable<std::optional<device::BatteryStatus>>&
    battery() const noexcept {
        return battery_;
    }
    /// Nothing where the kernel tells none; NetworkManager's word is `WifiSession`'s.
    [[nodiscard]] const observe::Observable<std::optional<device::WifiStatus>>&
    wifi() const noexcept {
        return wifi_;
    }

    /// Sets everything on the first call and once each minute has turned, and the battery and Wi-Fi
    /// again when a power supply changed.
    void service(Clock::time_point now);
    /// Reads the battery and Wi-Fi now, as a panel that shows them opens.
    void read();

  private:
    bool hour24_;
    device::BatteryReader batteryReader_;
    device::WifiReader wifiReader_;
    device::PowerEvents power_;
    /// When the clock next changes, on the minute boundary.
    Clock::time_point next_{};
    observe::Observable<std::string> clock_;
    observe::Observable<std::string> date_;
    observe::Observable<std::optional<device::BatteryStatus>> battery_;
    observe::Observable<std::optional<device::WifiStatus>> wifi_;
};

} // namespace opensu::app
