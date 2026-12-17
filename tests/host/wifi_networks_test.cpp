// The NetworkManager Wi-Fi backend against canned busctl output, shaped like the ROG Ally's: the
// signal of the network joined (which kernels without /proc/net/wireless only give this way), the
// networks folded by name with the connected one first, saved ones out of reach, the commands each
// change issues, the password kept off every command line, a new network saved for the player alone
// where saving it for everyone needs the administrator, and the read-only wrapper. Nothing here
// reaches the real bus.
#include "host/wifi_networks.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

#include <algorithm>
#include <map>
#include <string>
#include <variant>
#include <vector>

namespace {

using opensu::host::WifiLink;
using opensu::host::WifiNetwork;
using opensu::host::WifiNetworks;
using opensu::host::WifiState;
using opensu::launch::Captured;
using opensu::test::expect;
using Args = std::vector<std::string>;

constexpr const char* device = "/org/freedesktop/NetworkManager/Devices/3";
constexpr const char* homePoint = "/org/freedesktop/NetworkManager/AccessPoint/1";
constexpr const char* homeFar = "/org/freedesktop/NetworkManager/AccessPoint/2";
constexpr const char* cafePoint = "/org/freedesktop/NetworkManager/AccessPoint/3";
constexpr const char* workPoint = "/org/freedesktop/NetworkManager/AccessPoint/4";
constexpr const char* newPoint = "/org/freedesktop/NetworkManager/AccessPoint/5";
constexpr const char* homeSaved = "/org/freedesktop/NetworkManager/Settings/6";
constexpr const char* homeOlder = "/org/freedesktop/NetworkManager/Settings/5";
constexpr const char* awaySaved = "/org/freedesktop/NetworkManager/Settings/10";

// clang-format off
constexpr const char* managed = R"json({"type":"a{oa{sa{sv}}}","data":[{
"/org/freedesktop/NetworkManager":{"org.freedesktop.NetworkManager":{
 "WirelessEnabled":{"type":"b","data":true},"WirelessHardwareEnabled":{"type":"b","data":true}}},
"/org/freedesktop/NetworkManager/Settings/5":{"org.freedesktop.NetworkManager.Settings.Connection":{
 "VersionId":{"type":"t","data":2}}},
"/org/freedesktop/NetworkManager/Settings/6":{"org.freedesktop.NetworkManager.Settings.Connection":{
 "VersionId":{"type":"t","data":3}}},
"/org/freedesktop/NetworkManager/Settings/7":{"org.freedesktop.NetworkManager.Settings.Connection":{
 "VersionId":{"type":"t","data":2}}},
"/org/freedesktop/NetworkManager/Settings/10":{"org.freedesktop.NetworkManager.Settings.Connection":{
 "VersionId":{"type":"t","data":2}}},
"/org/freedesktop/NetworkManager/Devices/1":{"org.freedesktop.NetworkManager.Device":{
 "Interface":{"type":"s","data":"lo"},"State":{"type":"u","data":100}}},
"/org/freedesktop/NetworkManager/Devices/3":{"org.freedesktop.NetworkManager.Device":{
 "Interface":{"type":"s","data":"wlp6s0"},"State":{"type":"u","data":100},
 "StateReason":{"type":"(uu)","data":[100,0]},
 "ActiveConnection":{"type":"o","data":"/org/freedesktop/NetworkManager/ActiveConnection/2"}},
 "org.freedesktop.NetworkManager.Device.Wireless":{
 "AccessPoints":{"type":"ao","data":["/org/freedesktop/NetworkManager/AccessPoint/1",
  "/org/freedesktop/NetworkManager/AccessPoint/2","/org/freedesktop/NetworkManager/AccessPoint/3",
  "/org/freedesktop/NetworkManager/AccessPoint/4","/org/freedesktop/NetworkManager/AccessPoint/5",
  "/org/freedesktop/NetworkManager/AccessPoint/6"]},
 "ActiveAccessPoint":{"type":"o","data":"/org/freedesktop/NetworkManager/AccessPoint/1"}}},
"/org/freedesktop/NetworkManager/ActiveConnection/2":{"org.freedesktop.NetworkManager.Connection.Active":{
 "Connection":{"type":"o","data":"/org/freedesktop/NetworkManager/Settings/6"},
 "Id":{"type":"s","data":"Home profile"},"State":{"type":"u","data":2}}},
"/org/freedesktop/NetworkManager/AccessPoint/1":{"org.freedesktop.NetworkManager.AccessPoint":{
 "Flags":{"type":"u","data":3},"WpaFlags":{"type":"u","data":0},"RsnFlags":{"type":"u","data":392},
 "Ssid":{"type":"ay","data":[72,111,109,101]},"Strength":{"type":"y","data":56}}},
"/org/freedesktop/NetworkManager/AccessPoint/2":{"org.freedesktop.NetworkManager.AccessPoint":{
 "Flags":{"type":"u","data":1},"RsnFlags":{"type":"u","data":392},
 "Ssid":{"type":"ay","data":[72,111,109,101]},"Strength":{"type":"y","data":20}}},
"/org/freedesktop/NetworkManager/AccessPoint/3":{"org.freedesktop.NetworkManager.AccessPoint":{
 "Flags":{"type":"u","data":0},"WpaFlags":{"type":"u","data":0},"RsnFlags":{"type":"u","data":0},
 "Ssid":{"type":"ay","data":[67,97,102,101]},"Strength":{"type":"y","data":70}}},
"/org/freedesktop/NetworkManager/AccessPoint/4":{"org.freedesktop.NetworkManager.AccessPoint":{
 "Flags":{"type":"u","data":1},"RsnFlags":{"type":"u","data":512},
 "Ssid":{"type":"ay","data":[87,111,114,107]},"Strength":{"type":"y","data":40}}},
"/org/freedesktop/NetworkManager/AccessPoint/5":{"org.freedesktop.NetworkManager.AccessPoint":{
 "Flags":{"type":"u","data":1},"RsnFlags":{"type":"u","data":1024},
 "Ssid":{"type":"ay","data":[78,101,119]},"Strength":{"type":"y","data":30}}},
"/org/freedesktop/NetworkManager/AccessPoint/6":{"org.freedesktop.NetworkManager.AccessPoint":{
 "Flags":{"type":"u","data":1},"RsnFlags":{"type":"u","data":256},
 "Ssid":{"type":"ay","data":[]},"Strength":{"type":"y","data":90}}}
}]})json";
// clang-format on

std::string settingsOf(const std::string& ssid) {
    std::string bytes;
    for (const char c : ssid) {
        bytes += (bytes.empty() ? "" : ",") + std::to_string(static_cast<unsigned char>(c));
    }
    return R"({"type":"a{sa{sv}}","data":[{"connection":{"type":{"type":"s","data":"802-11-wireless"}},)"
           R"("802-11-wireless":{"ssid":{"type":"ay","data":[)" +
           bytes + "]}}}]}";
}

/// A fake busctl: canned answers for the reads, a record of every call.
struct Bus {
    std::vector<Args> calls;
    bool running = true;
    std::string refusal;
    /// NetworkManager's answer for saving a connection for everyone: "auth" as on the Ally.
    std::string modifySystem = "auth";

    opensu::host::Runner runner() {
        return [this](const std::string& program, const Args& args) -> std::optional<Captured> {
            expect(program == "busctl", "only busctl is run");
            calls.push_back(args);
            if (!running) {
                return Captured{1, "Failed to connect to bus: No such file or directory\n"};
            }
            const auto has = [&args](const char* word) {
                return std::ranges::find(args, word) != args.end();
            };
            if (has("GetManagedObjects")) {
                return Captured{0, managed};
            }
            if (has("GetSettings")) {
                const std::string& path = args[4];
                if (path == homeSaved || path == homeOlder) {
                    return Captured{0, settingsOf("Home")};
                }
                if (path == awaySaved) {
                    return Captured{0, settingsOf("Cottage")};
                }
                return Captured{0, R"({"type":"a{sa{sv}}","data":[{"connection":{}}]})"};
            }
            if (has("GetPermissions")) {
                return Captured{0, R"({"type":"a{ss}","data":[{)"
                                   R"("org.freedesktop.NetworkManager.network-control":"yes",)"
                                   R"("org.freedesktop.NetworkManager.settings.modify.system":")" +
                                       modifySystem + R"("}]})"};
            }
            if (!refusal.empty()) {
                return Captured{1, refusal};
            }
            return Captured{0, ""};
        };
    }

    [[nodiscard]] int count(const char* word) const {
        return static_cast<int>(std::ranges::count_if(calls, [word](const Args& args) {
            return std::ranges::find(args, word) != args.end();
        }));
    }
    /// The last change: a call that is not a read.
    [[nodiscard]] Args last() const {
        for (auto it = calls.rbegin(); it != calls.rend(); ++it) {
            if (std::ranges::find(*it, "GetManagedObjects") == it->end() &&
                std::ranges::find(*it, "GetSettings") == it->end()) {
                return *it;
            }
        }
        return {};
    }
};

/// Fake calls over sd-bus from openSU's process: what they were given.
struct Calls {
    opensu::host::ConnectionSettings settings;
    std::string device;
    std::string point;
    std::vector<std::string> removed;
    std::string refusal;

    opensu::host::NetworkManagerCalls calls() {
        return {.addAndActivate = [this](const opensu::host::ConnectionSettings& given,
                                         const std::string& to, const std::string& at,
                                         std::string& refused) -> std::optional<std::string> {
                    settings = given;
                    device = to;
                    point = at;
                    if (!refusal.empty()) {
                        refused = refusal;
                        return std::nullopt;
                    }
                    return std::string{"/org/freedesktop/NetworkManager/Settings/12"};
                },
                .remove =
                    [this](const std::string& path) {
                        removed.push_back(path);
                        return refusal;
                    }};
    }
    /// The text value at `setting`/`key`, empty when there is none.
    [[nodiscard]] std::string text(const char* setting, const char* key) const {
        const auto found = settings.find(setting);
        if (found == settings.end()) {
            return {};
        }
        const auto value = found->second.find(key);
        const auto* held =
            value == found->second.end() ? nullptr : std::get_if<std::string>(&value->second);
        return held != nullptr ? *held : std::string{};
    }
    /// Who the new connection is saved for: empty for everyone.
    [[nodiscard]] std::vector<std::string> permissions() const {
        const auto found = settings.find("connection");
        if (found == settings.end() || !found->second.contains("permissions")) {
            return {};
        }
        return std::get<std::vector<std::string>>(found->second.at("permissions"));
    }
};

const WifiNetwork& named(const WifiState& state, const std::string& ssid) {
    const auto found = std::ranges::find(state.networks, ssid, &WifiNetwork::ssid);
    expect(found != state.networks.end(), "the network is listed");
    return *found;
}

void readsTheSignalAndTheNetworks() {
    Bus bus;
    Calls nm;
    const auto wifi = opensu::host::makeNetworkManagerWifi(bus.runner(), nm.calls(), "bazzite");
    const WifiState state = wifi->read();
    expect(state.unavailable.empty() && state.device == device && state.interface == "wlp6s0",
           "the Wi-Fi device, not the loopback");
    expect(state.enabled && state.link == WifiLink::Connected, "on and connected");
    expect(state.signal == 56, "the joined access point's strength is the signal, 56%");
    expect(state.activeSsid == "Home", "the network is named by its saved connection");

    std::vector<std::string> order;
    order.reserve(state.networks.size());
    for (const WifiNetwork& network : state.networks) {
        order.push_back(network.ssid);
    }
    expect(order == std::vector<std::string>{"Home", "Cafe", "Work", "New", "Cottage"},
           "connected first, then by signal, then saved out of reach; the hidden one left out");
    const WifiNetwork& home = named(state, "Home");
    expect(home.connected && home.secured && home.strength == 56 && home.accessPoint == homePoint,
           "two access points of one name fold into the strongest");
    expect(home.saved == std::vector<std::string>{homeOlder, homeSaved},
           "both saved connections of the name, the newest last");
    expect(!named(state, "Cafe").secured && !named(state, "Cafe").connected, "an open network");
    expect(named(state, "Work").enterprise && named(state, "Work").accessPoint == workPoint,
           "an 802.1X network needs an enterprise sign-in");
    expect(named(state, "New").wpa3Only && !named(state, "New").enterprise, "WPA3 only");
    const WifiNetwork& cottage = named(state, "Cottage");
    expect(cottage.accessPoint.empty() && cottage.saved == std::vector<std::string>{awaySaved},
           "a saved network out of reach is still listed, to forget it");

    const int settingsReads = bus.count("GetSettings");
    static_cast<void>(wifi->read());
    expect(bus.count("GetSettings") == settingsReads,
           "saved connections are read once while their version stays");
    static_cast<void>(homeFar);
}

void readsNothingWithoutNetworkManager() {
    Bus bus;
    bus.running = false;
    Calls nm;
    const auto wifi = opensu::host::makeNetworkManagerWifi(bus.runner(), nm.calls(), "bazzite");
    const WifiState state = wifi->read();
    expect(state.unavailable == "NetworkManager is not running" && state.networks.empty(),
           "no NetworkManager, no Wi-Fi to show");
    const WifiState wired = opensu::host::parseNetworkManagerObjects(
        R"({"type":"a{oa{sa{sv}}}","data":[{"/org/freedesktop/NetworkManager":{}}]})", {});
    expect(wired.unavailable == "no Wi-Fi adapter", "a machine without a Wi-Fi device");
}

void changesIssueTheirCalls() {
    Bus bus;
    Calls nm;
    const auto wifi = opensu::host::makeNetworkManagerWifi(bus.runner(), nm.calls(), "bazzite");
    const WifiState state = wifi->read();

    expect(wifi->setEnabled(false).empty(), "Wi-Fi turns off");
    expect(bus.last() == Args{"--system", "set-property", "org.freedesktop.NetworkManager",
                              "/org/freedesktop/NetworkManager", "org.freedesktop.NetworkManager",
                              "WirelessEnabled", "b", "false"},
           "through NetworkManager's WirelessEnabled");

    expect(wifi->scan().empty(), "a scan is asked for");
    expect(bus.last().back() == "0" && bus.count("RequestScan") == 1,
           "RequestScan with no options");

    std::string added;
    WifiNetwork home = named(state, "Home");
    expect(wifi->connect(home, {}, &added).empty() && added.empty(), "a saved network joins");
    expect(bus.last() == Args{"--system", "--json=short", "call", "org.freedesktop.NetworkManager",
                              "/org/freedesktop/NetworkManager", "org.freedesktop.NetworkManager",
                              "ActivateConnection", "ooo", homeSaved, device, homePoint},
           "through its newest saved connection");

    expect(wifi->connect(named(state, "Cafe"), {}, &added).empty() &&
               added == "/org/freedesktop/NetworkManager/Settings/12",
           "an open network joins with a new connection, which is handed back");
    expect(nm.point == cafePoint && nm.device == device &&
               !nm.settings.contains("802-11-wireless-security") &&
               nm.permissions() == std::vector<std::string>{"user:bazzite"},
           "NetworkManager fills in its settings; saved for the player alone, as saving it for "
           "everyone would ask for the administrator");
    bus.modifySystem = "yes";
    expect(wifi->connect(named(state, "Cafe"), {}, &added).empty() && nm.permissions().empty(),
           "where the session may save for everyone, it is saved for everyone");
    bus.modifySystem = "auth";

    const std::size_t before = bus.calls.size();
    expect(wifi->connect(named(state, "New"), "correct horse", &added).empty() &&
               added == "/org/freedesktop/NetworkManager/Settings/12",
           "a secured network joins with its password");
    for (std::size_t i = before; i < bus.calls.size(); ++i) {
        expect(std::ranges::find(bus.calls[i], "correct horse") == bus.calls[i].end(),
               "the password is on no command line");
    }
    expect(nm.text("802-11-wireless-security", "psk") == "correct horse" &&
               nm.text("802-11-wireless-security", "key-mgmt") == "sae" && nm.device == device &&
               nm.point == newPoint,
           "it goes over the bus, WPA3 only as SAE");
    home.saved.clear();
    expect(wifi->connect(home, "hunter22", &added).empty() &&
               nm.text("802-11-wireless-security", "key-mgmt") == "wpa-psk",
           "a WPA2 network joins as wpa-psk");

    nm.refusal = "Insufficient privileges";
    expect(wifi->connect(home, "hunter22", &added) == "Insufficient privileges",
           "the bus's refusal is told");
    expect(wifi->connect(home, {}, &added) == "it needs a password",
           "a secured network that is not saved needs a password");
    expect(!wifi->connect(named(state, "Work"), "x", &added).empty(),
           "an enterprise network is refused");
    expect(wifi->connect(named(state, "Cottage"), {}, &added).empty(),
           "a saved network out of reach is still asked for");
    WifiNetwork forged = named(state, "Cafe");
    forged.accessPoint = "/org/freedesktop/NetworkManager/AccessPoint/1; rm";
    expect(wifi->connect(forged, {}, &added) == "not a Wi-Fi network", "a strange path is refused");

    expect(wifi->disconnect().empty() && bus.last()[4] == device && bus.last()[6] == "Disconnect",
           "leaving the network disconnects the device");
    nm.refusal.clear();
    expect(wifi->forget(homeSaved).empty() && nm.removed == std::vector<std::string>{homeSaved},
           "forgetting deletes the saved connection, from openSU's process");
    expect(wifi->forget("/etc/passwd") == "not a saved network", "only NetworkManager's paths");

    bus.refusal = "Call failed: Not authorized to control networking.\n";
    expect(wifi->disconnect() == "Not authorized to control networking.",
           "busctl's refusal is trimmed to its reason");
}

void readOnlyRefusesChanges() {
    Bus bus;
    Calls nm;
    const auto wifi = opensu::host::makeReadOnlyWifiNetworks(
        opensu::host::makeNetworkManagerWifi(bus.runner(), nm.calls(), "bazzite"), "hidden run");
    const WifiState state = wifi->read();
    expect(state.signal == 56, "a hidden run reads");
    std::string added;
    expect(wifi->setEnabled(false) == "hidden run" && wifi->scan() == "hidden run" &&
               wifi->connect(state.networks[1], {}, &added) == "hidden run" &&
               wifi->disconnect() == "hidden run" && wifi->forget(homeSaved) == "hidden run",
           "and changes nothing");
    expect(bus.count("ActivateConnection") == 0 && bus.count("set-property") == 0 &&
               bus.count("RequestScan") == 0 && nm.removed.empty() && nm.settings.empty(),
           "nothing reached the bus");
}

void settingsName() {
    expect(opensu::host::parseWifiSettingsSsid(settingsOf("Home")) == "Home", "a Wi-Fi profile");
    expect(
        !opensu::host::parseWifiSettingsSsid(R"({"type":"a{sa{sv}}","data":[{"connection":{}}]})"),
        "a wired profile has no network name");
    expect(!opensu::host::parseWifiSettingsSsid("not json"), "garbage");
}

} // namespace

int main() try {
    readsTheSignalAndTheNetworks();
    readsNothingWithoutNetworkManager();
    changesIssueTheirCalls();
    readOnlyRefusesChanges();
    settingsName();
    std::printf("wifi_networks: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
