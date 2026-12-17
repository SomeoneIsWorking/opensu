// wifi_networks — the machine's Wi-Fi as NetworkManager reports and changes it over D-Bus (service
// org.freedesktop.NetworkManager on the system bus): whether Wi-Fi is on, the networks in reach,
// the one connected and its signal, the saved ones. The backend reads and changes it through
// `busctl` run by a `Runner`, except adding and deleting a connection, which go over sd-bus from
// openSU's own process (`NetworkManagerCalls`): a password is then on no command line, and when
// NetworkManager wants the administrator, polkit asks openSU's own agent, which answers only for
// openSU's process. A new network is saved for the player alone where saving it for everyone needs
// the administrator, as nmcli does. Tests use a fake `WifiNetworks` or canned busctl output, never
// the real Wi-Fi.
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "runner.hpp"

namespace opensu::host {

/// One network name as the radios around report it: its access points folded into one.
struct WifiNetwork {
    std::string ssid;
    /// 0 to 100, the strongest of its access points.
    int strength{};
    /// Needs a password or a sign-in.
    bool secured{false};
    /// Needs an enterprise sign-in (802.1X), which openSU cannot ask for; such a network connects
    /// here only when it is saved already.
    bool enterprise{false};
    /// WPA3 only (SAE), with no WPA2 password to fall back to.
    bool wpa3Only{false};
    /// Old WEP security: a key rather than a WPA password.
    bool wep{false};
    bool connected{false};
    /// The strongest access point's object path, "/org/freedesktop/NetworkManager/AccessPoint/4".
    std::string accessPoint;
    /// The saved connections for this name, newest last; empty when it was never joined.
    std::vector<std::string> saved;

    bool operator==(const WifiNetwork&) const = default;
};

/// The Wi-Fi device's progress, as NetworkManager's NMDeviceState numbers it.
enum class WifiLink : unsigned char { Off, Disconnected, Connecting, Connected, Failed };

/// What NetworkManager holds now.
struct WifiState {
    /// Why there is no Wi-Fi to show ("NetworkManager is not running", "no Wi-Fi adapter");
    /// empty with one.
    std::string unavailable;
    /// The Wi-Fi device's object path and interface ("wlp6s0").
    std::string device;
    std::string interface;
    /// Wi-Fi switched on in NetworkManager, and not held off by a hardware switch.
    bool enabled{false};
    bool hardwareEnabled{true};
    WifiLink link{WifiLink::Off};
    /// NetworkManager's reason for the device's last change (NMDeviceStateReason), 0 for none.
    unsigned reason{};
    /// The network the device is on or joining, empty when none.
    std::string activeSsid;
    /// The connected network's signal, 0 to 100, while connected.
    std::optional<int> signal;
    /// The connected network first, then the ones in reach by signal, then saved ones out of reach.
    /// Hidden networks are left out.
    std::vector<WifiNetwork> networks;

    bool operator==(const WifiState&) const = default;
};

/// Every change returns an empty string when done, else why it was refused.
class WifiNetworks {
  public:
    virtual ~WifiNetworks() = default;

    [[nodiscard]] virtual WifiState read() = 0;
    virtual std::string setEnabled(bool enabled) = 0;
    /// Asks the device to look for networks; they show at a later read.
    virtual std::string scan() = 0;
    /// Joins `network`: through its saved connection when it has one and `password` is empty,
    /// else with a new connection holding `password` (empty for an open network). The join runs
    /// on after this returns; `read` shows how it goes. Returns the new connection's path through
    /// `added` when one was made, so a failed join can take it back.
    virtual std::string connect(const WifiNetwork& network, const std::string& password,
                                std::string* added) = 0;
    /// Leaves the network the device is on.
    virtual std::string disconnect() = 0;
    /// Deletes the saved connection at `path`.
    virtual std::string forget(const std::string& path) = 0;
};

/// One value of a connection's settings: text, or a list of text ("permissions").
using SettingValue = std::variant<std::string, std::vector<std::string>>;
/// A connection's settings: setting name ("802-11-wireless-security") to key to value.
using ConnectionSettings = std::map<std::string, std::map<std::string, SettingValue>>;

/// NetworkManager's calls that go over sd-bus from openSU's own process.
struct NetworkManagerCalls {
    /// AddAndActivateConnection with `settings` for a device and an access point: the new
    /// connection's path, or nothing with why not in `refused`.
    std::function<std::optional<std::string>(const ConnectionSettings& settings,
                                             const std::string& device,
                                             const std::string& accessPoint, std::string& refused)>
        addAndActivate;
    /// Deletes the saved connection at a path: empty when done, else why not.
    std::function<std::string(const std::string& path)> remove;
};

/// The real calls, on the system bus, letting polkit ask openSU's agent and waiting two minutes
/// for the answer.
[[nodiscard]] NetworkManagerCalls systemNetworkManagerCalls();

/// NetworkManager over the system bus, through `busctl` and `calls`. `user` is the player's login
/// name, which a connection saved for the player alone names.
[[nodiscard]] std::unique_ptr<WifiNetworks>
makeNetworkManagerWifi(Runner run, NetworkManagerCalls calls, std::string user);

/// Wraps `inner` so it can be read and nothing else: every change is refused with `reason`. For
/// hidden runs, which must never change the player's network.
[[nodiscard]] std::unique_ptr<WifiNetworks>
makeReadOnlyWifiNetworks(std::unique_ptr<WifiNetworks> inner, std::string reason);

/// `busctl --json=short call org.freedesktop.NetworkManager /org/freedesktop
/// org.freedesktop.DBus.ObjectManager GetManagedObjects` output as a state. `savedSsids` gives each
/// saved Wi-Fi connection's network name by its path.
[[nodiscard]] WifiState
parseNetworkManagerObjects(std::string_view json,
                           const std::map<std::string, std::string>& savedSsids);

/// The network name a saved connection's `GetSettings` output (busctl --json=short) holds, or
/// nothing when it is not a Wi-Fi connection.
[[nodiscard]] std::optional<std::string> parseWifiSettingsSsid(std::string_view json);

} // namespace opensu::host
