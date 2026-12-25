#include "host/wine_file_requests.hpp"
#include "host_services.hpp"

namespace opensu::app {

std::string HostServices::switchToSession(const config::Config& /*config*/) {
    return "session mode is only on Linux";
}

HostServices HostServices::detect(const config::Config& config, bool /*hidden*/,
                                  bool /*loginSession*/, launch::Containment /*containment*/) {
    HostServices services;
    services.fileRequests = host::serveWineFileRequests(config.runtimeDir / "files");
    return services;
}

} // namespace opensu::app
