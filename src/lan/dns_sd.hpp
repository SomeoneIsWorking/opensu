// dns_sd — this Painted Wall announced on the LAN as a `_paintedwall._tcp` DNS-SD service, and the
// other Painted Walls announced there, while it lives. One backend per OS: `dns_sd_avahi.cpp` on
// Linux, over Avahi's D-Bus API on a thread of its own; `dns_sd_android.cpp` on Android, NsdManager
// through the shell Activity; `dns_sd_bonjour.cpp` on macOS, mDNSResponder through dns_sd.h on a
// thread of its own; `dns_sd_windns.cpp` on Windows, dnsapi.dll's DNS-SD calls (Windows 10 version
// 1809 and newer). A service's TXT record carries its peer id (`id`), name (`name`) and protocol
// version
// (`v`); its own announcement is never listed. A peer is its id, the key its pairing is kept under.
// Its name is only what it is shown as, and two may share one: a clash on the LAN renames the
// service instance a backend announces, never the TXT name. Windows reports no clash, so its
// backend's instance carries the start of the id from the outset.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace paintedwall::lan {

/// The DNS-SD service type every Painted Wall announces.
inline constexpr std::string_view serviceType = "_paintedwall._tcp";
/// The protocol a service's `v` names.
inline constexpr std::string_view protocolVersion = "3";

/// What this Painted Wall announces.
struct Announcement {
    std::string id;
    std::string name;
    std::uint16_t port{0};
};

/// Another Painted Wall announced on the LAN, resolved to an IPv4 address.
struct Sighting {
    std::string id;
    std::string name;
    std::string address;
    std::uint16_t port{0};

    bool operator==(const Sighting&) const = default;
};

class ServiceDiscovery {
  public:
    virtual ~ServiceDiscovery() = default;

    /// The other Painted Walls announced now, one per peer id. Callable from any thread.
    [[nodiscard]] virtual std::vector<Sighting> sightings() const = 0;
    /// The service instance this one is announced as, which a clash on the LAN may have changed.
    [[nodiscard]] virtual std::string announcedName() const = 0;
};

/// The name this machine goes by on the LAN, which a Painted Wall the player has not named takes.
[[nodiscard]] std::string machineName();

/// Announces `self` and starts looking for the others; null with `error`, in words for the player,
/// when it cannot (no system bus or Avahi, mDNSResponder unreachable, a Windows too old).
[[nodiscard]] std::unique_ptr<ServiceDiscovery> startDiscovery(const Announcement& self,
                                                               std::string& error);

} // namespace paintedwall::lan
