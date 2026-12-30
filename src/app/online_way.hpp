// online_way — the path Play online found to the other player, for a game streamed over it. Whoever
// streams holds it, so the router's mapping and the bridge last as long as the stream.
#pragma once

#include <cstdint>
#include <memory>

#include "lan/pairing_keys.hpp"
#include "lucent/p2p/path_bridge.h"
#include "lucent/p2p/port_lease.h"
#include "stream/udp_socket.hpp"

namespace opensu::app {

struct OnlineWay {
    lan::StreamKeys keys;
    /// Where the other side is.
    stream::UdpAddress peer;
    /// The port to bind, 0 for a free one.
    std::uint16_t port{0};
    std::unique_ptr<lucent::p2p::PortLease> lease;
    std::unique_ptr<lucent::p2p::PathBridge> bridge;
};

} // namespace opensu::app
