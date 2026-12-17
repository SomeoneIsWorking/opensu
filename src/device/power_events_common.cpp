#include "power_events.hpp"

namespace opensu::device {

bool PowerEvents::isPowerSupply(std::string_view message) noexcept {
    constexpr std::string_view field{"SUBSYSTEM=power_supply"};
    std::size_t at = 0;
    while (at < message.size()) {
        std::size_t end = message.find('\0', at);
        if (end == std::string_view::npos) {
            end = message.size();
        }
        if (message.substr(at, end - at) == field) {
            return true;
        }
        at = end + 1;
    }
    return false;
}

} // namespace opensu::device
