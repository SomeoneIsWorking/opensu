#include "host_services.hpp"

namespace opensu::app {

std::string HostServices::switchToSession(const config::Config& /*config*/) {
    return "session mode is only on Linux";
}

HostServices HostServices::detect(const config::Config& /*config*/, bool /*hidden*/,
                                  bool /*loginSession*/, launch::Containment /*containment*/) {
    return {};
}

} // namespace opensu::app
