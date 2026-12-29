#include "port_link.hpp"

namespace opensu::port {

// A Windows port under Wine cannot reach a socket here, and an Android port is an app of its own.
std::unique_ptr<PortLink> PortLink::listen(const std::filesystem::path& /*socket*/,
                                           std::vector<Change> /*changes*/) {
    return nullptr;
}

} // namespace opensu::port
