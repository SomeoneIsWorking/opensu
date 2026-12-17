// power_events — tells when the machine's power supplies change (a charger plugged in or out, a
// battery's level or state), so the shell reads the battery again then, not only on its clock's
// minute tick. On Linux it hears the kernel's `power_supply` uevents (`NETLINK_KOBJECT_UEVENT`);
// elsewhere it never hears one.
#pragma once

#include <string_view>

namespace opensu::device {

class PowerEvents {
  public:
    PowerEvents();
    ~PowerEvents();
    PowerEvents(const PowerEvents&) = delete;
    PowerEvents& operator=(const PowerEvents&) = delete;
    PowerEvents(PowerEvents&&) = delete;
    PowerEvents& operator=(PowerEvents&&) = delete;

    /// Whether a power supply changed since the last call; never waits.
    [[nodiscard]] bool changed();

    /// Whether the kernel uevent `message` (NUL-separated "KEY=value" fields after its header) is a
    /// power supply's.
    [[nodiscard]] static bool isPowerSupply(std::string_view message) noexcept;

  private:
    int fd_{-1};
};

} // namespace opensu::device
