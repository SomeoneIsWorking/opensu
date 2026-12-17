#include "wifi_networks.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <utility>

#include <nlohmann/json.hpp>

#include "sd_bus.hpp"

namespace opensu::host {
namespace {

using json = nlohmann::json;

constexpr const char* service = "org.freedesktop.NetworkManager";
constexpr const char* managerPath = "/org/freedesktop/NetworkManager";
constexpr const char* managerInterface = "org.freedesktop.NetworkManager";
constexpr const char* deviceInterface = "org.freedesktop.NetworkManager.Device";
constexpr const char* wirelessInterface = "org.freedesktop.NetworkManager.Device.Wireless";
constexpr const char* accessPointInterface = "org.freedesktop.NetworkManager.AccessPoint";
constexpr const char* activeInterface = "org.freedesktop.NetworkManager.Connection.Active";
constexpr const char* connectionInterface = "org.freedesktop.NetworkManager.Settings.Connection";
constexpr const char* pathPrefix = "/org/freedesktop/NetworkManager/";
constexpr const char* noPath = "/";

// NM80211ApFlags and NM80211ApSecurityFlags.
constexpr std::uint32_t privacyFlag = 0x1;
constexpr std::uint32_t keyPsk = 0x100;
constexpr std::uint32_t key8021x = 0x200;
constexpr std::uint32_t keySae = 0x400;
constexpr std::uint32_t keySuiteB = 0x2000;

// NMDeviceState.
constexpr std::uint32_t stateUnavailable = 20;
constexpr std::uint32_t statePrepare = 40;
constexpr std::uint32_t stateSecondaries = 90;
constexpr std::uint32_t stateActivated = 100;
constexpr std::uint32_t stateFailed = 120;

const json none;

/// The `data` of property `name` in `properties`, or null when absent or malformed.
const json& property(const json& properties, const char* name) {
    if (!properties.is_object()) {
        return none;
    }
    const auto found = properties.find(name);
    if (found == properties.end() || !found->is_object()) {
        return none;
    }
    const auto data = found->find("data");
    return data == found->end() ? none : *data;
}

std::string textOf(const json& properties, const char* name) {
    const json& value = property(properties, name);
    return value.is_string() ? value.get<std::string>() : std::string{};
}

bool flagOf(const json& properties, const char* name) {
    const json& value = property(properties, name);
    return value.is_boolean() && value.get<bool>();
}

std::uint32_t numberOf(const json& properties, const char* name) {
    const json& value = property(properties, name);
    return value.is_number_unsigned() ? value.get<std::uint32_t>() : 0;
}

/// An `ay` as text: a network name.
std::string bytesOf(const json& value) {
    std::string text;
    if (!value.is_array()) {
        return text;
    }
    for (const json& byte : value) {
        if (byte.is_number_unsigned()) {
            text.push_back(static_cast<char>(byte.get<unsigned>() & 0xffU));
        }
    }
    return text;
}

const json& interfaceOf(const json& objects, const std::string& path, const char* name) {
    const auto object = objects.find(path);
    if (object == objects.end() || !object->is_object()) {
        return none;
    }
    const auto found = object->find(name);
    return found == object->end() ? none : *found;
}

/// The number a NetworkManager object path ends in, for ordering "Settings/9" before "/10".
long trailingNumber(const std::string& path) {
    const std::size_t slash = path.rfind('/');
    long number = 0;
    if (slash != std::string::npos) {
        std::from_chars(path.data() + slash + 1, path.data() + path.size(), number);
    }
    return number;
}

WifiLink linkOf(std::uint32_t state, bool enabled) {
    if (!enabled || state <= stateUnavailable) {
        return WifiLink::Off;
    }
    if (state >= statePrepare && state <= stateSecondaries) {
        return WifiLink::Connecting;
    }
    if (state == stateActivated) {
        return WifiLink::Connected;
    }
    return state == stateFailed ? WifiLink::Failed : WifiLink::Disconnected;
}

/// Whether `path` is a NetworkManager object path that is safe to put on a command line.
bool validPath(const std::string& path) {
    return path.starts_with(pathPrefix) &&
           path.size() > std::char_traits<char>::length(pathPrefix) &&
           std::ranges::all_of(path, [](char c) {
               return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '/';
           });
}

/// busctl's complaint as one clean line.
std::string reasonOf(std::string output) {
    constexpr const char* noise[] = {
        "Failed to call method:", "Call failed:", "Failed to set property:"};
    const std::size_t end = output.find('\n');
    if (end != std::string::npos) {
        output.resize(end);
    }
    for (const char* prefix : noise) {
        if (output.starts_with(prefix)) {
            output.erase(0, std::char_traits<char>::length(prefix));
        }
    }
    const auto blank = [](char c) {
        return std::isspace(static_cast<unsigned char>(c)) != 0;
    };
    output.erase(output.begin(), std::ranges::find_if_not(output, blank));
    while (!output.empty() && blank(output.back())) {
        output.pop_back();
    }
    return output.empty() ? "NetworkManager refused" : output;
}

/// A network as one access point reports it.
WifiNetwork networkOf(const std::string& path, const json& point) {
    WifiNetwork made;
    made.ssid = bytesOf(property(point, "Ssid"));
    made.strength = std::clamp(static_cast<int>(numberOf(point, "Strength")), 0, 100);
    const std::uint32_t keys = numberOf(point, "WpaFlags") | numberOf(point, "RsnFlags");
    made.secured = (numberOf(point, "Flags") & privacyFlag) != 0 ||
                   (keys & (keyPsk | key8021x | keySae | keySuiteB)) != 0;
    made.enterprise = (keys & (key8021x | keySuiteB)) != 0 && (keys & (keyPsk | keySae)) == 0;
    made.wpa3Only = (keys & keySae) != 0 && (keys & keyPsk) == 0;
    made.wep = (numberOf(point, "Flags") & privacyFlag) != 0 && keys == 0;
    made.accessPoint = path;
    return made;
}

class NetworkManagerWifi final : public WifiNetworks {
  public:
    NetworkManagerWifi(Runner run, NetworkManagerCalls calls, std::string user)
        : run_{std::move(run)}, calls_{std::move(calls)}, user_{std::move(user)} {
    }

    WifiState read() override {
        WifiState unreachable;
        unreachable.unavailable = "NetworkManager is not running";
        const std::optional<launch::Captured> out =
            run_("busctl", {"--system", "--json=short", "call", service, "/org/freedesktop",
                            "org.freedesktop.DBus.ObjectManager", "GetManagedObjects"});
        if (!out || out->status != 0) {
            return unreachable;
        }
        learnSaved(out->output);
        return parseNetworkManagerObjects(out->output, savedSsids());
    }

    std::string setEnabled(bool enabled) override {
        return finish(
            run_("busctl", {"--system", "set-property", service, managerPath, managerInterface,
                            "WirelessEnabled", "b", enabled ? "true" : "false"}));
    }

    std::string scan() override {
        const std::string device = read().device;
        if (device.empty()) {
            return "no Wi-Fi adapter";
        }
        return finish(call({device, wirelessInterface, "RequestScan", "a{sv}", "0"}));
    }

    std::string connect(const WifiNetwork& network, const std::string& password,
                        std::string* added) override {
        const WifiState state = read();
        if (state.device.empty()) {
            return state.unavailable.empty() ? "no Wi-Fi adapter" : state.unavailable;
        }
        const std::string point = network.accessPoint.empty() ? noPath : network.accessPoint;
        if (point != noPath && !validPath(point)) {
            return "not a Wi-Fi network";
        }
        if (password.empty() && !network.saved.empty()) {
            const std::string& saved = network.saved.back();
            if (!validPath(saved)) {
                return "not a saved network";
            }
            return finish(call({managerPath, managerInterface, "ActivateConnection", "ooo", saved,
                                state.device, point}));
        }
        if (point == noPath) {
            return "it is out of reach";
        }
        if (network.enterprise) {
            return "it needs an enterprise sign-in, which can't be entered here";
        }
        if (network.secured && password.empty()) {
            return "it needs a password";
        }
        // NetworkManager fills in the rest from the access point, an open network's all of it.
        ConnectionSettings settings;
        if (!mayModifySystem() && !user_.empty()) {
            settings["connection"]["permissions"] = std::vector<std::string>{"user:" + user_};
        }
        if (network.secured) {
            auto& security = settings["802-11-wireless-security"];
            if (network.wep) {
                security["key-mgmt"] = std::string{"none"};
                security["wep-key0"] = password;
            } else {
                security["key-mgmt"] = std::string{network.wpa3Only ? "sae" : "wpa-psk"};
                security["psk"] = password;
            }
        }
        std::string refused;
        const std::optional<std::string> made =
            calls_.addAndActivate(settings, state.device, point, refused);
        if (!made) {
            return refused.empty() ? std::string{"NetworkManager refused"} : refused;
        }
        if (added != nullptr) {
            *added = *made;
        }
        return {};
    }

    std::string disconnect() override {
        const std::string device = read().device;
        if (device.empty()) {
            return "no Wi-Fi adapter";
        }
        return finish(call({device, deviceInterface, "Disconnect"}));
    }

    std::string forget(const std::string& path) override {
        if (!validPath(path)) {
            return "not a saved network";
        }
        saved_.erase(path);
        return calls_.remove(path);
    }

  private:
    /// What is known of one saved connection: the settings version it was read at, and its name.
    struct Saved {
        std::uint64_t version{};
        std::optional<std::string> ssid;
    };

    std::optional<launch::Captured> call(std::vector<std::string> arguments) {
        std::vector<std::string> full{"--system", "--json=short", "call", service};
        full.insert(full.end(), std::make_move_iterator(arguments.begin()),
                    std::make_move_iterator(arguments.end()));
        return run_("busctl", full);
    }

    static std::string finish(const std::optional<launch::Captured>& out) {
        if (!out) {
            return "busctl is not installed";
        }
        return out->status == 0 ? std::string{} : reasonOf(out->output);
    }

    /// Whether NetworkManager lets this session save a connection for everyone without asking for
    /// the administrator; otherwise a new one is saved for the player alone, which it lets.
    bool mayModifySystem() {
        const std::optional<launch::Captured> out =
            call({managerPath, managerInterface, "GetPermissions"});
        if (!out || out->status != 0) {
            return false;
        }
        const json parsed = json::parse(out->output, nullptr, false);
        if (!parsed.is_object() || !parsed.contains("data") || !parsed["data"].is_array() ||
            parsed["data"].empty() || !parsed["data"][0].is_object()) {
            return false;
        }
        const json& answers = parsed["data"][0];
        const auto found = answers.find("org.freedesktop.NetworkManager.settings.modify.system");
        return found != answers.end() && found->is_string() && found->get<std::string>() == "yes";
    }

    /// Reads the name of each saved connection that is new or changed since the last read.
    void learnSaved(std::string_view text) {
        const json parsed = json::parse(text, nullptr, false);
        if (!parsed.is_object() || !parsed.contains("data") || !parsed["data"].is_array() ||
            parsed["data"].empty() || !parsed["data"][0].is_object()) {
            return;
        }
        std::map<std::string, Saved> kept;
        for (const auto& [path, object] : parsed["data"][0].items()) {
            if (!object.is_object()) {
                continue;
            }
            const auto connection = object.find(connectionInterface);
            if (connection == object.end() || !validPath(path)) {
                continue;
            }
            const json& version = property(*connection, "VersionId");
            const std::uint64_t now =
                version.is_number_unsigned() ? version.get<std::uint64_t>() : 0;
            const auto known = saved_.find(path);
            if (known != saved_.end() && known->second.version == now) {
                kept.emplace(path, known->second);
                continue;
            }
            const std::optional<launch::Captured> out =
                call({path, connectionInterface, "GetSettings"});
            kept.emplace(path,
                         Saved{now, out && out->status == 0 ? parseWifiSettingsSsid(out->output)
                                                            : std::nullopt});
        }
        saved_ = std::move(kept);
    }

    [[nodiscard]] std::map<std::string, std::string> savedSsids() const {
        std::map<std::string, std::string> names;
        for (const auto& [path, saved] : saved_) {
            if (saved.ssid) {
                names.emplace(path, *saved.ssid);
            }
        }
        return names;
    }

    Runner run_;
    NetworkManagerCalls calls_;
    std::string user_;
    std::map<std::string, Saved> saved_;
};

class ReadOnlyWifiNetworks final : public WifiNetworks {
  public:
    ReadOnlyWifiNetworks(std::unique_ptr<WifiNetworks> inner, std::string reason)
        : inner_{std::move(inner)}, reason_{std::move(reason)} {
    }

    WifiState read() override {
        return inner_->read();
    }
    std::string setEnabled(bool) override {
        return reason_;
    }
    std::string scan() override {
        return reason_;
    }
    std::string connect(const WifiNetwork&, const std::string&, std::string*) override {
        return reason_;
    }
    std::string disconnect() override {
        return reason_;
    }
    std::string forget(const std::string&) override {
        return reason_;
    }

  private:
    std::unique_ptr<WifiNetworks> inner_;
    std::string reason_;
};

/// Appends `value` to `message` as a variant: a string, or a list of strings.
int appendVariant(sd_bus_message* message, const SettingValue& value) {
    if (const auto* text = std::get_if<std::string>(&value)) {
        int code = sd_bus_message_open_container(message, 'v', "s");
        if (code >= 0) {
            code = sd_bus_message_append(message, "s", text->c_str());
        }
        return code >= 0 ? sd_bus_message_close_container(message) : code;
    }
    int code = sd_bus_message_open_container(message, 'v', "as");
    if (code >= 0) {
        code = sd_bus_message_open_container(message, 'a', "s");
    }
    for (const std::string& item : std::get<std::vector<std::string>>(value)) {
        if (code >= 0) {
            code = sd_bus_message_append(message, "s", item.c_str());
        }
    }
    if (code >= 0) {
        code = sd_bus_message_close_container(message);
    }
    return code >= 0 ? sd_bus_message_close_container(message) : code;
}

/// Appends `settings` to `message` as an `a{sa{sv}}`.
int appendSettings(sd_bus_message* message, const ConnectionSettings& settings) {
    int code = sd_bus_message_open_container(message, 'a', "{sa{sv}}");
    for (const auto& [name, values] : settings) {
        if (code >= 0) {
            code = sd_bus_message_open_container(message, 'e', "sa{sv}");
        }
        if (code >= 0) {
            code = sd_bus_message_append(message, "s", name.c_str());
        }
        if (code >= 0) {
            code = sd_bus_message_open_container(message, 'a', "{sv}");
        }
        for (const auto& [key, value] : values) {
            if (code >= 0) {
                code = sd_bus_message_open_container(message, 'e', "sv");
            }
            if (code >= 0) {
                code = sd_bus_message_append(message, "s", key.c_str());
            }
            if (code >= 0) {
                code = appendVariant(message, value);
            }
            if (code >= 0) {
                code = sd_bus_message_close_container(message);
            }
        }
        if (code >= 0) {
            code = sd_bus_message_close_container(message);
        }
        if (code >= 0) {
            code = sd_bus_message_close_container(message);
        }
    }
    return code >= 0 ? sd_bus_message_close_container(message) : code;
}

/// How long a call may wait, the administrator's password asked on the way: two minutes.
constexpr std::uint64_t callTimeoutMicroseconds = 120ULL * 1000 * 1000;

/// The system bus, or nothing with why not in `refused`.
std::optional<sdbus::Bus> systemBus(std::string& refused) {
    sd_bus* opened = nullptr;
    if (const int code = sd_bus_open_system(&opened); code < 0) {
        refused = std::string{"the system bus can't be reached: "} + std::strerror(-code);
        return std::nullopt;
    }
    return sdbus::Bus{opened};
}

/// A call of NetworkManager's on `path`, polkit allowed to ask openSU's agent.
sdbus::Message newCall(sd_bus* bus, const char* path, const char* interface, const char* method,
                       int& code) {
    sd_bus_message* made = nullptr;
    code = sd_bus_message_new_method_call(bus, &made, service, path, interface, method);
    sdbus::Message call{made};
    if (code >= 0) {
        code = sd_bus_message_set_allow_interactive_authorization(call.get(), 1);
    }
    return call;
}

} // namespace

WifiState parseNetworkManagerObjects(std::string_view text,
                                     const std::map<std::string, std::string>& savedSsids) {
    WifiState state;
    state.unavailable = "NetworkManager is not running";
    const json parsed = json::parse(text, nullptr, false);
    if (!parsed.is_object() || !parsed.contains("data") || !parsed["data"].is_array() ||
        parsed["data"].empty() || !parsed["data"][0].is_object()) {
        return state;
    }
    const json& objects = parsed["data"][0];
    const json& manager = interfaceOf(objects, managerPath, managerInterface);
    state.hardwareEnabled = flagOf(manager, "WirelessHardwareEnabled");
    state.enabled = flagOf(manager, "WirelessEnabled") && state.hardwareEnabled;
    state.unavailable = "no Wi-Fi adapter";
    for (const auto& [path, object] : objects.items()) {
        if (!object.is_object() || !object.contains(wirelessInterface)) {
            continue;
        }
        if (!state.device.empty() && trailingNumber(path) >= trailingNumber(state.device)) {
            continue;
        }
        state.device = path;
    }
    if (state.device.empty()) {
        return state;
    }
    state.unavailable.clear();
    const json& device = interfaceOf(objects, state.device, deviceInterface);
    const json& wireless = interfaceOf(objects, state.device, wirelessInterface);
    state.interface = textOf(device, "Interface");
    state.link = linkOf(numberOf(device, "State"), state.enabled);
    const json& reason = property(device, "StateReason");
    if (reason.is_array() && reason.size() == 2 && reason[1].is_number_unsigned()) {
        state.reason = reason[1].get<unsigned>();
    }

    // The network joined or being joined: its saved connection's name, else its access point's.
    const std::string active = textOf(device, "ActiveConnection");
    if (!active.empty() && active != noPath) {
        const std::string profile =
            textOf(interfaceOf(objects, active, activeInterface), "Connection");
        if (const auto saved = savedSsids.find(profile); saved != savedSsids.end()) {
            state.activeSsid = saved->second;
        }
    }
    const std::string activePoint = textOf(wireless, "ActiveAccessPoint");
    if (!activePoint.empty() && activePoint != noPath) {
        const json& point = interfaceOf(objects, activePoint, accessPointInterface);
        if (state.activeSsid.empty()) {
            state.activeSsid = bytesOf(property(point, "Ssid"));
        }
        if (state.link == WifiLink::Connected) {
            state.signal = std::clamp(static_cast<int>(numberOf(point, "Strength")), 0, 100);
        }
    }
    if (state.link == WifiLink::Off || state.link == WifiLink::Disconnected ||
        state.link == WifiLink::Failed) {
        state.activeSsid.clear();
    }

    // Each name in reach, its strongest access point standing for it.
    const json& points = property(wireless, "AccessPoints");
    if (state.enabled && points.is_array()) {
        for (const json& entry : points) {
            if (!entry.is_string()) {
                continue;
            }
            const std::string path = entry.get<std::string>();
            WifiNetwork seen = networkOf(path, interfaceOf(objects, path, accessPointInterface));
            if (seen.ssid.empty()) {
                continue;
            }
            const auto known = std::ranges::find(state.networks, seen.ssid, &WifiNetwork::ssid);
            if (known == state.networks.end()) {
                state.networks.push_back(std::move(seen));
            } else if (seen.strength > known->strength) {
                *known = std::move(seen);
            }
        }
    }
    // Saved networks, in reach or not, so one out of reach can still be forgotten.
    std::vector<std::pair<std::string, std::string>> saved{savedSsids.begin(), savedSsids.end()};
    std::ranges::sort(saved, [](const auto& a, const auto& b) {
        return trailingNumber(a.first) < trailingNumber(b.first);
    });
    for (const auto& [path, ssid] : saved) {
        if (ssid.empty()) {
            continue;
        }
        auto known = std::ranges::find(state.networks, ssid, &WifiNetwork::ssid);
        if (known == state.networks.end()) {
            WifiNetwork away;
            away.ssid = ssid;
            state.networks.push_back(std::move(away));
            known = std::prev(state.networks.end());
        }
        known->saved.push_back(path);
    }
    for (WifiNetwork& network : state.networks) {
        network.connected = state.link == WifiLink::Connected && network.ssid == state.activeSsid;
    }
    std::ranges::sort(state.networks, [](const WifiNetwork& a, const WifiNetwork& b) {
        if (a.connected != b.connected) {
            return a.connected;
        }
        const bool aNear = !a.accessPoint.empty();
        const bool bNear = !b.accessPoint.empty();
        if (aNear != bNear) {
            return aNear;
        }
        if (a.strength != b.strength) {
            return a.strength > b.strength;
        }
        return a.ssid < b.ssid;
    });
    return state;
}

std::optional<std::string> parseWifiSettingsSsid(std::string_view text) {
    const json parsed = json::parse(text, nullptr, false);
    if (!parsed.is_object() || !parsed.contains("data") || !parsed["data"].is_array() ||
        parsed["data"].empty() || !parsed["data"][0].is_object()) {
        return std::nullopt;
    }
    const json& settings = parsed["data"][0];
    const auto wireless = settings.find("802-11-wireless");
    if (wireless == settings.end()) {
        return std::nullopt;
    }
    return bytesOf(property(*wireless, "ssid"));
}

NetworkManagerCalls systemNetworkManagerCalls() {
    NetworkManagerCalls calls;
    calls.addAndActivate = [](const ConnectionSettings& settings, const std::string& device,
                              const std::string& accessPoint,
                              std::string& refused) -> std::optional<std::string> {
        std::optional<sdbus::Bus> bus = systemBus(refused);
        if (!bus) {
            return std::nullopt;
        }
        int code = 0;
        const sdbus::Message call =
            newCall(bus->get(), managerPath, managerInterface, "AddAndActivateConnection", code);
        if (code >= 0) {
            code = appendSettings(call.get(), settings);
        }
        if (code >= 0) {
            code = sd_bus_message_append(call.get(), "oo", device.c_str(), accessPoint.c_str());
        }
        if (code < 0) {
            refused = std::string{"the request couldn't be made: "} + std::strerror(-code);
            return std::nullopt;
        }
        sdbus::BusError error;
        sd_bus_message* answered = nullptr;
        code = sd_bus_call(bus->get(), call.get(), callTimeoutMicroseconds, error.get(), &answered);
        const sdbus::Message reply{answered};
        if (code < 0) {
            refused = error.text(code);
            return std::nullopt;
        }
        const char* connection = nullptr;
        const char* active = nullptr;
        if (sd_bus_message_read(reply.get(), "oo", &connection, &active) < 0 ||
            connection == nullptr) {
            return std::string{};
        }
        return std::string{connection};
    };
    calls.remove = [](const std::string& path) -> std::string {
        std::string refused;
        std::optional<sdbus::Bus> bus = systemBus(refused);
        if (!bus) {
            return refused;
        }
        int code = 0;
        const sdbus::Message call =
            newCall(bus->get(), path.c_str(), connectionInterface, "Delete", code);
        if (code < 0) {
            return std::string{"the request couldn't be made: "} + std::strerror(-code);
        }
        sdbus::BusError error;
        sd_bus_message* answered = nullptr;
        code = sd_bus_call(bus->get(), call.get(), callTimeoutMicroseconds, error.get(), &answered);
        const sdbus::Message reply{answered};
        return code < 0 ? error.text(code) : std::string{};
    };
    return calls;
}

std::unique_ptr<WifiNetworks> makeNetworkManagerWifi(Runner run, NetworkManagerCalls calls,
                                                     std::string user) {
    return std::make_unique<NetworkManagerWifi>(std::move(run), std::move(calls), std::move(user));
}

std::unique_ptr<WifiNetworks> makeReadOnlyWifiNetworks(std::unique_ptr<WifiNetworks> inner,
                                                       std::string reason) {
    return std::make_unique<ReadOnlyWifiNetworks>(std::move(inner), std::move(reason));
}

} // namespace opensu::host
