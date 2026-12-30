// network_television — `Television` over the Android TV remote service: a worker finds TVs through
// Avahi, pairs, and keeps one connection open for a while after a press, so a held volume button
// does not connect each time. What pairing left (the key, the TV and its fingerprint) goes to the
// player's secrets through `Kept`.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "television.hpp"

namespace opensu::tv {

/// Where the pairing is kept, as one text.
struct Kept {
    /// Empty when there is none.
    std::function<std::string()> read;
    /// Keeps it, or with an empty text forgets it.
    std::function<void(const std::string&)> write;
};

struct NetworkTelevisionParts {
    Kept kept;
    /// The TVs announced now; blocks for a few seconds.
    std::function<std::vector<FoundTv>()> find;
    std::uint16_t remotePort;
    std::uint16_t pairingPort;
};

/// The TVs in `avahi-browse -rpt _androidtvremote2._tcp`'s output, one for each name.
[[nodiscard]] std::vector<FoundTv> tvsIn(const std::string& browsed);

/// Every call into `parts` is made on the worker.
[[nodiscard]] std::unique_ptr<Television> makeNetworkTelevision(NetworkTelevisionParts parts);

/// The one on the real network, keeping its pairing through `kept`.
[[nodiscard]] std::unique_ptr<Television> makeNetworkTelevision(Kept kept);

} // namespace opensu::tv
