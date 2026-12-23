#include "machine_status.hpp"

#include <ctime>

#include "clock/local_time.hpp"
#include "ui/clock_text.hpp"

namespace opensu::app {

void MachineStatus::service(Clock::time_point now) {
    // Asked on the minute too, which reads the level as it falls: the kernel need not announce it.
    const bool supplied = power_.changed();
    if (now < next_) {
        if (supplied) {
            read();
        }
        return;
    }
    const auto wall = std::chrono::system_clock::now();
    const std::time_t seconds = std::chrono::system_clock::to_time_t(wall);
    const std::tm parts = clock::localTime(seconds);
    const auto millisecond = static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(wall.time_since_epoch()).count() %
        1000);
    clock_.set(ui::ClockText::format(parts.tm_hour, parts.tm_min, hour24_));
    date_.set(ui::ClockText::date(parts.tm_wday, parts.tm_mday, parts.tm_mon));
    next_ = now + ui::ClockText::untilNextMinute(parts.tm_sec, millisecond);
    read();
}

void MachineStatus::read() {
    battery_.set(batteryReader_.read());
    wifi_.set(wifiReader_.read());
}

} // namespace opensu::app
