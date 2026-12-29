// link_way — the way a stream goes: over the LAN, or over the internet on the path Play online
// found.
#pragma once

#include <cstddef>
#include <cstdint>

#include "packet_seal.hpp"
#include "stream_wire.hpp"

namespace opensu::stream {

enum class LinkWay : std::uint8_t { Lan, Internet };

/// The most bytes of coded data one datagram carries: sealed, it fits a 1500-byte Ethernet frame on
/// the LAN, and over the internet the 1280 bytes every line and tunnel (PPPoE, Tailscale) takes.
[[nodiscard]] constexpr std::size_t videoPacketBytes(LinkWay way) noexcept {
    return way == LinkWay::Internet ? 1180 : 1400;
}
/// The payload of each probe datagram: as big as a full video packet's.
[[nodiscard]] constexpr std::size_t probeBytes(LinkWay way) noexcept {
    return wire::videoHeaderBytes + videoPacketBytes(way);
}
/// A probe datagram as it crosses the link, its payload sealed: as big as a full video datagram.
[[nodiscard]] constexpr std::size_t probeDatagramBytes(LinkWay way) noexcept {
    return probeBytes(way) + sealOverhead;
}

} // namespace opensu::stream
