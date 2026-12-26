// wifi — whether the machine is on Wi-Fi and how strong its signal is: the kernel's wireless
// interfaces and /proc/net/wireless on Linux; no other OS reports one yet. Kernels built without
// wireless extensions (CONFIG_CFG80211_WEXT) have no /proc/net/wireless: there the signal is not
// known here, and `app::WifiSession` reads it from NetworkManager instead.
#pragma once

#include <algorithm>
#include <filesystem>
#include <optional>

namespace opensu::device {

struct WifiStatus {
    bool connected{false};
    /// Signal strength, 0 to 100; nothing when not connected or when it is not known.
    std::optional<int> percent;

    bool operator==(const WifiStatus&) const = default;
};

class WifiReader {
  public:
    /// The system's: /sys/class/net and /proc/net/wireless on Linux. With a `standIn`, a test
    /// run's state (`Config::wifiStandIn`), which `read` gives.
    explicit WifiReader(std::optional<WifiStatus> standIn = std::nullopt);
    /// The interfaces under `net` and the signal table `wireless`.
    WifiReader(std::filesystem::path net, std::filesystem::path wireless);

    /// The first wireless interface's state, or nothing when the machine has none.
    [[nodiscard]] std::optional<WifiStatus> read() const;

    /// The 0-100 strength of a signal at `dbm`, as NetworkManager scales it.
    [[nodiscard]] static constexpr int percentOf(int dbm) noexcept {
        return std::clamp(2 * (dbm + 100), 0, 100);
    }

  private:
    std::filesystem::path net_;
    std::filesystem::path wireless_;
    std::optional<WifiStatus> standIn_;
};

} // namespace opensu::device
