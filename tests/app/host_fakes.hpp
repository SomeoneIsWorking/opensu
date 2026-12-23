// Fakes of the machine's services and the mixer for the controller tests: they record what was
// asked and never touch the machine.
#pragma once

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "audio/volume_backend.hpp"
#include "host/backlight.hpp"
#include "host/bluetooth.hpp"
#include "host/power.hpp"
#include "host/session_mode.hpp"
#include "host/wifi_networks.hpp"

namespace opensu::test {

class FakePower final : public host::Power {
  public:
    std::string perform(host::PowerAction action) override {
        performed.push_back(action);
        return refusal;
    }
    bool sleepBlocked() override {
        return false;
    }

    std::vector<host::PowerAction> performed;
    std::string refusal;
};

class FakeSessionMode final : public host::SessionMode {
  public:
    bool installed() const override {
        return isInstalled;
    }
    std::string installBlocker() const override {
        return blocker;
    }
    host::RootStep stage() override {
        return host::RootStep{.program = "pkexec", .args = {"/bin/sh", "install-session.sh"}};
    }
    host::InstallResult install() override {
        ++installs;
        if (results.empty()) {
            return {};
        }
        const host::InstallResult next = results.front();
        results.erase(results.begin());
        return next;
    }
    std::string switchToSession() override {
        calls.emplace_back("session");
        return refusal;
    }
    std::string switchToDesktop() override {
        calls.emplace_back("desktop");
        return refusal;
    }

    bool isInstalled{false};
    std::string blocker;
    std::string refusal;
    /// The results the installs give, in order; a missing one is a success.
    std::vector<host::InstallResult> results;
    int installs{0};
    std::vector<std::string> calls;
};

class FakeBluetooth final : public host::Bluetooth {
  public:
    host::BluetoothState read() override {
        return state;
    }
    std::string setPowered(bool powered) override {
        return note("power " + std::to_string(powered), [&] {
            state.adapter->powered = powered;
        });
    }
    std::string startDiscovery() override {
        return note("scan", [&] {
            state.scanning = true;
        });
    }
    std::string stopDiscovery() override {
        return note("stop", [&] {
            state.scanning = false;
        });
    }
    std::string pair(const std::string& path) override {
        return note("pair " + path, [&] {
            find(path).paired = true;
        });
    }
    std::string connect(const std::string& path) override {
        return note("connect " + path, [&] {
            find(path).connected = true;
        });
    }
    std::string disconnect(const std::string& path) override {
        return note("disconnect " + path, [&] {
            find(path).connected = false;
        });
    }
    std::string setTrusted(const std::string& path, bool trusted) override {
        return note("trust " + path, [&] {
            find(path).trusted = trusted;
        });
    }
    std::string remove(const std::string& path) override {
        return note("remove " + path, [&] {
            std::erase_if(state.devices, [&](const host::BluetoothDevice& device) {
                return device.path == path;
            });
        });
    }

    host::BluetoothState state;
    std::vector<std::string> log;
    std::string refusal;

  private:
    host::BluetoothDevice& find(const std::string& path) {
        for (host::BluetoothDevice& device : state.devices) {
            if (device.path == path) {
                return device;
            }
        }
        return state.devices.front();
    }
    template <class Apply> std::string note(std::string what, Apply apply) {
        log.push_back(std::move(what));
        if (refusal.empty()) {
            apply();
        }
        return refusal;
    }
};

/// An adapter and two devices: a paired pad and a headset not yet paired.
inline host::BluetoothState pairedPadAndHeadset() {
    host::BluetoothState state;
    state.adapter = host::BluetoothAdapter{"/org/bluez/hci0", "hci0", "AA:BB", true};
    state.devices = {
        host::BluetoothDevice{"/d/pad", "11:22", "Pro Pad", "input-gaming", true, false, true, 80},
        host::BluetoothDevice{"/d/buds", "33:44", "Buds", "audio-headset", false, false, false,
                              std::nullopt}};
    return state;
}

class FakeBacklight final : public host::Backlight {
  public:
    std::optional<int> percent() override {
        return level;
    }
    std::string setPercent(int next) override {
        level = next;
        return {};
    }

    int level{50};
};

class FakeMixer final : public audio::VolumeBackend {
  public:
    [[nodiscard]] std::string_view name() const override {
        return "fake";
    }
    std::optional<audio::VolumeState> read() override {
        return state;
    }
    bool setPercent(int percent) override {
        state.percent = percent;
        return true;
    }
    bool setMuted(bool muted) override {
        state.muted = muted;
        return true;
    }
    std::vector<audio::AudioDevice> sinks() override {
        return outputs;
    }
    bool setDefaultSink(const std::string& id) override {
        for (audio::AudioDevice& sink : outputs) {
            sink.isDefault = sink.id == id;
        }
        return true;
    }

    std::vector<audio::AudioDevice> sources() override {
        return inputs;
    }
    bool setDefaultSource(const std::string& id) override {
        for (audio::AudioDevice& source : inputs) {
            source.isDefault = source.id == id;
        }
        return true;
    }
    bool setSourcePercent(const std::string& id, int percent) override {
        std::ranges::find(inputs, id, &audio::AudioDevice::id)->level.percent = percent;
        return true;
    }

    audio::VolumeState state{40, false};
    std::vector<audio::AudioDevice> outputs{{"1", "Speakers", true}, {"2", "Headphones", false}};
    std::vector<audio::AudioDevice> inputs{{"3", "Headset", true}, {"4", "Webcam", false}};
};

/// NetworkManager's Wi-Fi as the tests want it: a join takes effect only when a check says so.
class FakeWifi final : public host::WifiNetworks {
  public:
    host::WifiState read() override {
        return state;
    }
    std::string setEnabled(bool enabled) override {
        return note(enabled ? "on" : "off", [&] {
            state.enabled = enabled;
        });
    }
    std::string scan() override {
        return note("scan", [] {
        });
    }
    std::string connect(const host::WifiNetwork& network, const std::string& password,
                        std::string* added) override {
        return note("connect " + network.ssid + (password.empty() ? "" : " with " + password), [&] {
            if (added != nullptr && (network.saved.empty() || !password.empty())) {
                *added = "/added/" + network.ssid;
            }
        });
    }
    std::string disconnect() override {
        return note("disconnect", [&] {
            state.link = host::WifiLink::Disconnected;
            state.activeSsid.clear();
            state.signal.reset();
        });
    }
    std::string forget(const std::string& path) override {
        return note("forget " + path, [] {
        });
    }

    host::WifiState state;
    std::vector<std::string> log;
    std::string refusal;

  private:
    template <class Apply> std::string note(std::string what, Apply apply) {
        log.push_back(std::move(what));
        if (refusal.empty()) {
            apply();
        }
        return refusal;
    }
};

/// Wi-Fi on Home (saved, secured, 56%), with an open café and a secured attic network in reach and
/// a saved cottage out of reach.
inline host::WifiState onHomeWifi() {
    host::WifiState state;
    state.device = "/nm/Devices/3";
    state.interface = "wlp6s0";
    state.enabled = true;
    state.link = host::WifiLink::Connected;
    state.activeSsid = "Home";
    state.signal = 56;
    const auto network = [](std::string ssid, int strength, bool secured, std::string point,
                            std::vector<std::string> saved) {
        host::WifiNetwork made;
        made.ssid = std::move(ssid);
        made.strength = strength;
        made.secured = secured;
        made.accessPoint = std::move(point);
        made.saved = std::move(saved);
        return made;
    };
    state.networks = {network("Home", 56, true, "/nm/AccessPoint/1", {"/nm/Settings/6"}),
                      network("Cafe", 70, false, "/nm/AccessPoint/2", {}),
                      network("Attic", 40, true, "/nm/AccessPoint/3", {}),
                      network("Cottage", 0, true, {}, {"/nm/Settings/10"})};
    state.networks.front().connected = true;
    return state;
}

} // namespace opensu::test
