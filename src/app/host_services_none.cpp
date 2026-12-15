#include "host_services.hpp"

namespace opensu::app {

std::string HostServices::switchToSession(const config::Config& /*config*/) {
    return "session mode is only on Linux";
}

HostServices HostServices::detect(const config::Config& /*config*/, bool /*hidden*/) {
    return {};
}

} // namespace opensu::app
