#include "devices_controller.hpp"

#include <algorithm>
#include <iterator>
#include <memory>
#include <string>
#include <utility>

#include "devices_screen.hpp"
#include "gpu2d/ui/screen.hpp"
#include "ui/entry_screen.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

using ui::RowKind;
using ui::SettingsRow;

constexpr const char* bluetoothTabId = "bluetooth";
constexpr const char* networkPrefix = "wifi:";
constexpr const char* wifiPowerId = "wifi.power";
constexpr const char* wifiNetworksId = "wifi.networks";
constexpr const char* wifiRescanId = "wifi.rescan";
constexpr const char* passwordCardId = "devices/wifi/password";
/// The longest WPA password, and the shortest.
constexpr std::size_t longestPassword = 63;
constexpr std::size_t shortestPassword = 8;
constexpr const char* audioTabId = "audio";
constexpr const char* displayTabId = "display";
constexpr const char* devicePrefix = "bt:";
constexpr const char* padPrefix = "pad:";
constexpr const char* sinkPrefix = "sink:";
constexpr const char* screenSinkPrefix = "screenSink:";
constexpr const char* sourcePrefix = "source:";
constexpr const char* sinkLevelPrefix = "level.sink:";
constexpr const char* sourceLevelPrefix = "level.source:";
constexpr const char* followId = "audio.follow";
constexpr const char* screenPrefix = "screen:";
constexpr const char* remapId = "pads.remap";
constexpr const char* interfaceSoundsId = "audio.interface";
constexpr const char* joyConSplitPrefix = "joycons.split:";
constexpr const char* joyConJoinPrefix = "joycons.join:";
constexpr const char* padUpPrefix = "pads.up:";
constexpr const char* disconnectId = "pads.disconnect";
constexpr const char* noPadId = "pads.none";
constexpr const char* pairPrefix = "xbox.pair:";
constexpr const char* poweroffPrefix = "xbox.off:";
constexpr const char* installGamesPrefix = "paired.install:";

std::string joined(const std::vector<std::string>& parts, const char* between) {
    std::string text;
    for (const std::string& part : parts) {
        text += (text.empty() ? "" : between) + part;
    }
    return text;
}

std::string percentOf(int percent) {
    return std::to_string(percent) + "%";
}

/// What a device row reads under its name.
std::string deviceNote(const host::BluetoothDevice& device) {
    std::vector<std::string> parts{device.paired ? "Paired" : "Not paired"};
    if (device.connected) {
        parts.emplace_back("Connected");
    }
    if (device.battery) {
        parts.push_back("Battery " + percentOf(*device.battery));
    }
    return joined(parts, " · ");
}

/// What a network's row reads under its name.
std::string networkNote(const host::WifiNetwork& network) {
    std::vector<std::string> parts;
    if (network.connected) {
        parts.emplace_back("Connected");
    } else if (!network.saved.empty()) {
        parts.emplace_back("Saved");
    }
    parts.push_back(network.accessPoint.empty() ? std::string{"Out of reach"}
                                                : "Signal " + percentOf(network.strength));
    if (network.enterprise) {
        parts.emplace_back("Needs a work or school sign-in");
    } else {
        parts.emplace_back(network.secured ? "Secured" : "Open");
    }
    return joined(parts, " · ");
}

/// Whether a network can be joined from here: in reach, and either saved or asking at most a
/// password.
bool joinable(const host::WifiNetwork& network) {
    return !network.accessPoint.empty() && (!network.saved.empty() || !network.enterprise);
}

/// The Wi-Fi row while NetworkManager has not answered yet.
SettingsRow wifiCheckingRow() {
    return ui::makeRow("wifi.checking", RowKind::Info, "Wi-Fi", "Asking NetworkManager",
                       "Checking");
}

/// The switch turning Wi-Fi on and off.
SettingsRow wifiPowerRow(const host::WifiState& state) {
    std::string note;
    if (!state.hardwareEnabled) {
        note = "Held off by the machine's wireless switch";
    } else if (!state.enabled) {
        note = "Off";
    } else if (state.link == host::WifiLink::Connected) {
        note = "Connected to " + state.activeSsid;
        if (state.signal) {
            note += " · Signal " + percentOf(*state.signal);
        }
    } else if (state.link == host::WifiLink::Connecting && !state.activeSsid.empty()) {
        note = "Connecting to " + state.activeSsid;
    } else {
        note = "Not connected";
    }
    return ui::makeToggle(wifiPowerId, "Wi-Fi", std::move(note), state.enabled);
}

/// The Bluetooth row while BlueZ has not answered yet.
SettingsRow checkingRow() {
    return ui::makeRow("bluetooth.checking", RowKind::Info, "Bluetooth", "Asking BlueZ",
                       "Checking");
}

/// The switch turning the adapter on and off.
SettingsRow powerRow(const host::BluetoothAdapter& adapter) {
    return ui::makeToggle("bluetooth.power", "Bluetooth",
                          adapter.name + " (" + adapter.address + ")", adapter.powered);
}

/// What pressing A on a device does.
std::string deviceVerb(const host::BluetoothDevice& device) {
    if (!device.paired) {
        return "Pair";
    }
    return device.connected ? "Disconnect" : "Connect";
}

/// The rows saying what Wii games play: a DolphinBar's mode, Bluetooth Wii Remotes.
void addWiiRemoteRows(std::vector<SettingsRow>& rows, const device::WiiRemotes& remotes) {
    if (remotes.dolphinBars > 0) {
        rows.push_back(ui::makeRow("wii.bar", RowKind::Info, "DolphinBar (Wii Remote mode)",
                                   remotes.barsReachable
                                       ? "Wii games play the remotes synced to it"
                                       : "Dolphin cannot open it: install Dolphin's udev rules",
                                   ""));
    }
    if (remotes.otherModeBars > 0) {
        rows.push_back(ui::makeRow("wii.bar.mode", RowKind::Info, "DolphinBar",
                                   "Switch it to mode 4 (Wii Remote) to play Wii games on "
                                   "real Wii Remotes",
                                   ""));
    }
    if (remotes.bluetoothRemotes > 0) {
        const int count = remotes.bluetoothRemotes;
        rows.push_back(ui::makeRow("wii.bluetooth", RowKind::Info,
                                   count == 1 ? std::string{"Wii Remote"}
                                              : std::to_string(count) + " Wii Remotes",
                                   "Connected over Bluetooth, for Wii games", ""));
    }
}

/// A controller's row id: its dongle's and its `gip` adapter's names.
std::string poweroffId(const device::XboxDongle& dongle, const device::XboxController& pad) {
    return poweroffPrefix + dongle.id + "/" + pad.adapter.filename().string();
}

/// What a dongle's row says under its name and on its right.
std::pair<std::string, std::string> dongleWords(const device::XboxDongle& dongle) {
    if (dongle.health == device::DongleHealth::NoDriver) {
        return {"The xone driver is not loaded for it", "Not working"};
    }
    if (dongle.health == device::DongleHealth::NotResponding) {
        return {"Not found. The USB device at port " + dongle.id +
                    " is stuck connecting: if it is the adapter, unplug it and plug it in again",
                "Not responding"};
    }
    if (dongle.health == device::DongleHealth::Asleep) {
        return {"It stopped answering: unplug it and plug it in again", "Not working"};
    }
    if (!dongle.controllable) {
        return {"Pairing needs xone's udev rule (setup.sh install)", ""};
    }
    if (dongle.pairing) {
        return {"Pairing: hold the pair button on the controller", "Stop pairing"};
    }
    const std::size_t count = dongle.controllers.size();
    return {count == 0   ? std::string{"No controller connected"}
            : count == 1 ? std::string{"1 controller connected"}
                         : std::to_string(count) + " controllers connected",
            "Start pairing"};
}

/// Each Xbox wireless adapter's row, then its controllers' rows.
void addXboxRows(std::vector<SettingsRow>& rows, const std::vector<device::XboxDongle>& dongles) {
    for (const device::XboxDongle& dongle : dongles) {
        const auto [note, verb] = dongleWords(dongle);
        const bool acts = dongle.health == device::DongleHealth::Working && dongle.controllable;
        rows.push_back(ui::makeRow(pairPrefix + dongle.id, acts ? RowKind::Action : RowKind::Info,
                                   "Xbox wireless adapter", note, verb));
        if (dongle.health != device::DongleHealth::Working) {
            continue;
        }
        for (const device::XboxController& pad : dongle.controllers) {
            rows.push_back(ui::makeRow(poweroffId(dongle, pad), RowKind::Action, pad.name,
                                       "On the Xbox wireless adapter", "Disconnect"));
        }
    }
}

std::string heldText(const std::vector<gamepad::Button>& held,
                     std::span<const gamepad::BackButton> back) {
    std::vector<std::string> names;
    names.reserve(held.size());
    for (const gamepad::Button button : held) {
        const auto named = std::ranges::find(back, button, &gamepad::BackButton::button);
        names.emplace_back(named != back.end() ? named->name : gamepad::prompt(button));
    }
    return names.empty() ? "Press a button" : joined(names, "  ");
}

/// A pad's row: its name, its player and battery, and the buttons it holds now.
SettingsRow padRow(const ControllerStatus& pad, std::span<const gamepad::BackButton> back) {
    std::vector<std::string> parts{"Player " + std::to_string(pad.player)};
    if (pad.battery) {
        parts.push_back("Battery " + percentOf(pad.battery->percent) +
                        (pad.battery->charging ? ", charging" : ""));
    }
    return ui::makeRow(padPrefix + pad.id, RowKind::Info, pad.name, joined(parts, " · "),
                       heldText(pad.held, back));
}

/// The row under a Joy-Con pair that splits it, or under the first of two halves that joins them.
std::optional<SettingsRow> joyConRow(const ControllerStatus& pad,
                                     std::span<const ControllerStatus> pads) {
    if (pad.joyCons == gamepad::JoyCons::Joined) {
        return ui::makeRow(joyConSplitPrefix + pad.id, RowKind::Action, "Use as two controllers",
                           "Each Joy-Con is held sideways. SL and SR together do it too", "Split");
    }
    const auto half = std::ranges::find(pads, gamepad::JoyCons::Half, &ControllerStatus::joyCons);
    const bool two =
        std::ranges::count(pads, gamepad::JoyCons::Half, &ControllerStatus::joyCons) > 1;
    if (!two || half->id != pad.id) {
        return std::nullopt;
    }
    return ui::makeRow(joyConJoinPrefix + pad.id, RowKind::Action, "Use as one controller",
                       "A left and a right Joy-Con together. L and R together do it too", "Join");
}

/// The row under every pad but the first that puts it one player number earlier.
std::optional<SettingsRow> padUpRow(const ControllerStatus& pad) {
    if (pad.player == 1) {
        return std::nullopt;
    }
    const std::string earlier = "player " + std::to_string(pad.player - 1);
    return ui::makeRow(padUpPrefix + pad.id, RowKind::Action, "Make it " + earlier,
                       "Kept for the next time it connects. A game sees it from its next start",
                       "Move up");
}

} // namespace

bool DevicesController::isOpen() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    return std::ranges::any_of(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const DevicesScreen*>(screen) != nullptr;
    });
}

std::string DevicesController::tab() const {
    if (!isOpen() || !tabs_) {
        return {};
    }
    const auto found = std::ranges::find(*tabs_, chosen_, &ui::SettingsCategory::id);
    return found == tabs_->end() ? std::string{} : found->label;
}

bool DevicesController::showsWifi() const {
    return wifi_ != nullptr && isOpen() && chosen_ == devicesWifiTab;
}

std::optional<device::WifiStatus> DevicesController::wifiStatus() const {
    return wifi_ != nullptr ? wifi_->status() : std::nullopt;
}

std::optional<std::string> DevicesController::wifiSummary() const {
    if (wifi_ == nullptr || (wifi_->known() && !wifi_->available())) {
        return std::nullopt;
    }
    if (!wifi_->known()) {
        return "Checking";
    }
    const host::WifiState& state = wifi_->state();
    if (!state.enabled) {
        return "Off";
    }
    return state.link == host::WifiLink::Connected ? "Connected to " + state.activeSsid
                                                   : std::string{"Not connected"};
}

const host::WifiNetwork* DevicesController::networkOf(const std::string& id) const {
    if (wifi_ == nullptr || !id.starts_with(networkPrefix)) {
        return nullptr;
    }
    const std::string ssid = id.substr(std::string_view{networkPrefix}.size());
    const auto& networks = wifi_->state().networks;
    const auto found = std::ranges::find(networks, ssid, &host::WifiNetwork::ssid);
    return found == networks.end() ? nullptr : &*found;
}

bool DevicesController::showsBluetooth() const {
    return bluetooth_ != nullptr && isOpen() && chosen_ == bluetoothTabId;
}

const host::BluetoothDevice* DevicesController::deviceOf(const std::string& id) const {
    if (bluetooth_ == nullptr || !id.starts_with(devicePrefix)) {
        return nullptr;
    }
    const std::string path = id.substr(std::string_view{devicePrefix}.size());
    const auto& devices = bluetooth_->state().devices;
    const auto found = std::ranges::find(devices, path, &host::BluetoothDevice::path);
    return found == devices.end() ? nullptr : &*found;
}

const std::vector<ui::SettingsCategory>& DevicesController::tabs() {
    if (!tabs_ || follows_.stale()) {
        refreshedAt_ = Clock::now();
        readDongles();
        tabs_.emplace();
        if (wifi_ != nullptr && (!wifi_->known() || wifi_->available())) {
            tabs_->push_back(wifiTab());
        }
        if (bluetooth_ != nullptr) {
            tabs_->push_back(bluetoothTab());
        }
        tabs_->push_back(controllersTab());
        tabs_->push_back(audioTab());
        tabs_->push_back(displayTab());
        const std::vector<PairedDevice> paired =
            hooks_.pairedDevices ? hooks_.pairedDevices() : std::vector<PairedDevice>{};
        if (!paired.empty()) {
            tabs_->push_back(pairedTab(paired));
        }
        follows_.built();
    }
    return *tabs_;
}

std::string DevicesController::contents() {
    std::string names;
    for (const ui::SettingsCategory& tab : tabs()) {
        // Without the count a tab may end in.
        names += (names.empty() ? "" : ", ") + tab.label.substr(0, tab.label.find(" ("));
    }
    return names;
}

SettingsRow DevicesController::disconnectRow() {
    return ui::makeRow(disconnectId, ui::RowKind::Action, "Disconnect controller",
                       "The controller you press it with", "");
}

std::vector<SettingsRow> DevicesController::wifiRows() const {
    if (wifi_ == nullptr || (wifi_->known() && !wifi_->available())) {
        return {};
    }
    if (!wifi_->known()) {
        return {wifiCheckingRow()};
    }
    return {wifiPowerRow(wifi_->state()),
            ui::makeRow(wifiNetworksId, RowKind::Action, "Wi-Fi networks", "Join one, forget one",
                        "Open")};
}

ui::SettingsCategory DevicesController::wifiTab() const {
    ui::SettingsCategory tab{devicesWifiTab, "Wi-Fi", {}};
    if (!wifi_->known()) {
        tab.rows.push_back(wifiCheckingRow());
        return tab;
    }
    const host::WifiState& state = wifi_->state();
    tab.rows.push_back(wifiPowerRow(state));
    if (!wifi_->busyWith().empty()) {
        tab.rows.push_back(ui::makeRow("wifi.busy", RowKind::Info, wifi_->busyWith(),
                                       "NetworkManager is working on it", "Please wait"));
    }
    if (const std::string joining = wifi_->joining(); !joining.empty()) {
        tab.rows.push_back(ui::makeRow("wifi.joining", RowKind::Info, "Connecting to " + joining,
                                       "NetworkManager is joining it", "Please wait"));
    }
    if (!state.enabled) {
        return tab;
    }
    tab.rows.push_back(ui::makeRow(wifiRescanId, RowKind::Action, "Look for networks again",
                                   "Networks nearby show as they are found", "Look again"));
    if (state.networks.empty()) {
        tab.rows.push_back(
            ui::makeRow("wifi.none", RowKind::Info, "No networks found yet", "Still looking", ""));
    }
    for (const host::WifiNetwork& network : state.networks) {
        const bool acts = network.connected || joinable(network);
        ui::SettingsRow row =
            ui::makeRow(networkPrefix + network.ssid, acts ? RowKind::Action : RowKind::Info,
                        network.ssid, networkNote(network),
                        network.connected ? "Disconnect"
                        : acts            ? "Connect"
                                          : "");
        if (!network.saved.empty()) {
            row.secondary = "Forget";
        }
        tab.rows.push_back(std::move(row));
    }
    return tab;
}

std::vector<SettingsRow> DevicesController::bluetoothSwitch() const {
    if (bluetooth_ == nullptr) {
        return {};
    }
    if (!bluetooth_->known()) {
        return {checkingRow()};
    }
    const std::optional<host::BluetoothAdapter>& adapter = bluetooth_->state().adapter;
    if (!adapter) {
        return {};
    }
    return {powerRow(*adapter)};
}

ui::SettingsCategory DevicesController::bluetoothTab() const {
    ui::SettingsCategory tab{bluetoothTabId, "Bluetooth", {}};
    const host::BluetoothState& state = bluetooth_->state();
    if (!bluetooth_->known()) {
        tab.rows.push_back(checkingRow());
        return tab;
    }
    if (!state.adapter) {
        tab.rows.push_back(ui::makeRow("bluetooth.unavailable", RowKind::Info, "Bluetooth",
                                       state.unavailable, "Not available"));
        return tab;
    }
    const host::BluetoothAdapter& adapter = *state.adapter;
    tab.rows.push_back(powerRow(adapter));
    if (!bluetooth_->busyWith().empty()) {
        tab.rows.push_back(ui::makeRow("bluetooth.busy", RowKind::Info, bluetooth_->busyWith(),
                                       "BlueZ is working on it", "Please wait"));
    }
    if (!adapter.powered) {
        return tab;
    }
    const std::string& refused = bluetooth_->scanRefusal();
    tab.rows.push_back(ui::makeRow("bluetooth.scan", RowKind::Info, "Scanning for devices",
                                   refused.empty() ? "Put the device in pairing mode" : refused,
                                   bluetooth_->scanning() ? "Scanning"
                                   : refused.empty()      ? "Starting"
                                                          : "Not scanning"));
    tab.rows.push_back(ui::makeRow("bluetooth.rescan", RowKind::Action, "Restart scanning",
                                   "When the scan seems stuck", "Restart"));
    if (state.devices.empty()) {
        tab.rows.push_back(
            ui::makeRow("bluetooth.none", RowKind::Info, "No devices yet", "Scan to find one", ""));
    }
    for (const host::BluetoothDevice& device : state.devices) {
        ui::SettingsRow row = ui::makeRow(devicePrefix + device.path, RowKind::Action, device.name,
                                          deviceNote(device), deviceVerb(device));
        if (device.paired) {
            row.secondary = "Forget";
        }
        tab.rows.push_back(std::move(row));
    }
    return tab;
}

std::vector<SettingsRow> DevicesController::padRows() const {
    std::vector<SettingsRow> rows;
    const std::vector<ControllerStatus> pads = controllers_.controllers(Clock::now());
    if (pads.empty()) {
        rows.push_back(ui::makeRow(noPadId, RowKind::Info, "No controller connected",
                                   "Plug one in, or pair it on the Bluetooth tab", ""));
    }
    for (const ControllerStatus& pad : pads) {
        rows.push_back(padRow(pad, backButtons_));
    }
    return rows;
}

ui::SettingsCategory DevicesController::controllersTab() const {
    ui::SettingsCategory tab{devicesControllersTab, "Controllers", {}};
    const std::vector<ControllerStatus> pads = controllers_.controllers(Clock::now());
    if (pads.empty()) {
        tab.rows = padRows();
    }
    for (const ControllerStatus& pad : pads) {
        tab.rows.push_back(padRow(pad, backButtons_));
        if (std::optional<SettingsRow> joyCons = joyConRow(pad, pads)) {
            tab.rows.push_back(std::move(*joyCons));
        }
        if (std::optional<SettingsRow> up = padUpRow(pad); up && hooks_.movePadUp) {
            tab.rows.push_back(std::move(*up));
        }
        std::ranges::move(calibration_.rows(pad), std::back_inserter(tab.rows));
        if (std::optional<SettingsRow> gyro = gyro_.row(pad)) {
            tab.rows.push_back(std::move(*gyro));
        }
    }
    std::ranges::move(lights_.rows(), std::back_inserter(tab.rows));
    addWiiRemoteRows(tab.rows, hooks_.wiiRemotes());
    addXboxRows(tab.rows, dongles_);
    tab.rows.push_back(ui::makeRow(remapId, RowKind::Action, "Shortcut remapping",
                                   "Buttons and chords, the Guide menu's included", "Open"));
    return tab;
}

ui::SettingsCategory DevicesController::audioTab() const {
    ui::SettingsCategory tab{audioTabId, "Audio", {}};
    addSystem(tab.rows, {SystemControl::Volume, SystemControl::Mute});
    tab.rows.push_back(ui::makeRow(interfaceSoundsId, RowKind::Action, "Interface sounds",
                                   "Their volume, which ones play, and the menu music", "Open"));
    if (const std::optional<ScreenSound::Reading>& reading = screenSound_.reading();
        reading && !reading->sinks.empty()) {
        const bool following = screenSound_.chosen().empty();
        const std::optional<audio::NamedSink> playing = screenSound_.target();
        tab.rows.push_back(
            ui::makeRow("audio.screen", RowKind::Info, "Shown screen", screenSound_.summary(), ""));
        tab.rows.push_back(ui::makeRow(followId, following ? RowKind::Info : RowKind::Action,
                                       "Follow the screen",
                                       "Sound plays where the picture is, or the system default "
                                       "while the screen has none",
                                       following ? "On" : "Use"));
        for (const audio::NamedSink& sink : reading->sinks) {
            const bool chosen = !following && playing && playing->sink == sink.sink;
            tab.rows.push_back(ui::makeRow(screenSinkPrefix + sink.sink,
                                           chosen ? RowKind::Info : RowKind::Action,
                                           sink.description, {}, chosen ? "In use" : "Use"));
        }
        addInputsAndLevels(tab.rows);
        return tab;
    }
    if (const std::string why = outputs_.unavailable(); !why.empty()) {
        tab.rows.push_back(
            ui::makeRow("audio.missing", RowKind::Info, "Audio output", why, "Not available"));
        return tab;
    }
    if (outputs_.sinks().empty()) {
        tab.rows.push_back(ui::makeRow("audio.none", RowKind::Info, "No output found",
                                       "The mixer lists none", ""));
    }
    for (const audio::AudioDevice& sink : outputs_.sinks()) {
        tab.rows.push_back(ui::makeRow(sinkPrefix + sink.id,
                                       sink.isDefault ? RowKind::Info : RowKind::Action, sink.name,
                                       {}, sink.isDefault ? "In use" : "Use"));
    }
    addInputsAndLevels(tab.rows);
    return tab;
}

void DevicesController::addSystem(std::vector<SettingsRow>& rows,
                                  std::initializer_list<SystemControl> controls) const {
    if (system_ == nullptr) {
        return;
    }
    for (const SystemControl control : controls) {
        std::ranges::move(system_->rows(control), std::back_inserter(rows));
    }
}

void DevicesController::addInputsAndLevels(std::vector<SettingsRow>& rows) const {
    if (!outputs_.sources().empty()) {
        rows.push_back(ui::makeHeading("Microphone"));
    }
    for (const audio::AudioDevice& source : outputs_.sources()) {
        rows.push_back(ui::makeRow(sourcePrefix + source.id,
                                   source.isDefault ? RowKind::Info : RowKind::Action, source.name,
                                   {}, source.isDefault ? "In use" : "Use"));
    }
    std::vector<SettingsRow> levels;
    const auto add = [&levels](const char* prefix, const audio::AudioDevice& device) {
        levels.push_back(ui::makeSlider(
            prefix + device.id, device.name, device.level.muted ? "Muted" : std::string{},
            ui::SliderRange{device.level.percent, 0, 100, audio::volumeStep, "%"}));
    };
    for (const audio::AudioDevice& sink : outputs_.sinks()) {
        if (!sink.isDefault) {
            add(sinkLevelPrefix, sink);
        }
    }
    for (const audio::AudioDevice& source : outputs_.sources()) {
        add(sourceLevelPrefix, source);
    }
    if (!levels.empty()) {
        rows.push_back(ui::makeHeading("Volume of each device"));
        std::ranges::move(levels, std::back_inserter(rows));
    }
}

ui::SettingsCategory DevicesController::displayTab() const {
    ui::SettingsCategory tab{displayTabId, "Display", {}};
    const bool choosable = shownScreens_ && !shownScreens_->empty();
    tab.rows.push_back(ui::makeRow(
        "output", RowKind::Info, "Output",
        choosable ? "" : "Set by the session that runs " OPENSU_DISPLAY_NAME, hooks_.output()));
    if (choosable) {
        for (const host::Screen& screen : *shownScreens_) {
            tab.rows.push_back(ui::makeRow(
                screenPrefix + screen.id, screen.inUse ? RowKind::Info : RowKind::Action,
                screen.name, screen.mode, screen.inUse ? "In use" : "Use"));
        }
    }
    addSystem(tab.rows, {SystemControl::Brightness, SystemControl::InterfaceSize});
    return tab;
}

ui::SettingsCategory DevicesController::pairedTab(const std::vector<PairedDevice>& devices) {
    ui::SettingsCategory tab{pairedTabId, "Paired devices", {}};
    for (const PairedDevice& device : devices) {
        tab.rows.push_back(ui::makeHeading(device.name));
        const std::string id = installGamesPrefix + device.id;
        if (!device.inReach) {
            tab.rows.push_back(ui::makeRow(id, RowKind::Info, "Install games",
                                           "It can't be reached on this network now.", "Away"));
        } else if (!device.installs) {
            tab.rows.push_back(
                ui::makeRow(id, RowKind::Info, "Install games",
                            "On " + device.name +
                                ", turn on control for this device in Settings › LAN, or "
                                "update " OPENSU_DISPLAY_NAME " there.",
                            "Not allowed"));
        } else {
            tab.rows.push_back(ui::makePage(
                id, "Install games", "Pick one here; it downloads on " + device.name + ".",
                device.games ? std::to_string(*device.games) + " to install" : "Reading"));
        }
    }
    return tab;
}

void DevicesController::open() {
    if (isOpen()) {
        return;
    }
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    outputs_.refresh();
    readScreens();
    if (wifi_ != nullptr) {
        wifi_->readSoon();
    }
    if (bluetooth_ != nullptr) {
        bluetooth_->readSoon();
    }
    if (wifi_ != nullptr && (!wifi_->known() || wifi_->available())) {
        chosen_ = devicesWifiTab;
    } else {
        chosen_ = bluetooth_ != nullptr ? bluetoothTabId : devicesControllersTab;
    }
    refresh();
    navigator_.push(std::make_unique<DevicesScreen>(*this, chrome_));
}

void DevicesController::openAt(const std::string& tab, const std::string& row) {
    open();
    choose(tab);
    // A row that only informs takes no focus; the tab shown has it then.
    if (row.empty() || !navigator_.focus(row)) {
        static_cast<void>(navigator_.focus("tabs/" + tab));
    }
}

void DevicesController::close() {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const DevicesScreen*>(screen) != nullptr;
    });
    if (found == open.end()) {
        return;
    }
    // input-sound.md 3.4 Close: the player dismisses a panel.
    sounds_.play(audio::Effect::Close);
    navigator_.closeFrom(**found);
}

void DevicesController::refresh() {
    follows_.mark();
}

void DevicesController::choose(const std::string& tab) {
    if (tab == chosen_) {
        return;
    }
    chosen_ = tab;
    if (tab == audioTabId) {
        // The outputs are read when the tab is reached, not on a timer.
        outputs_.refresh();
    }
    if (tab == displayTabId) {
        readScreens();
    }
    if (tab == devicesWifiTab && wifi_ != nullptr) {
        // A fresh look at the networks as the tab is reached.
        wifi_->readSoon();
    }
    refresh();
}

void DevicesController::showTabs() {
    while (navigator_.active() && dynamic_cast<const DevicesScreen*>(navigator_.top()) == nullptr) {
        navigator_.pop();
    }
    const auto* screen = dynamic_cast<const DevicesScreen*>(navigator_.top());
    if (screen != nullptr && navigator_.focus(screen->tabId())) {
        sounds_.play(audio::Effect::Navigation);
    }
}

void DevicesController::tick(Clock::time_point now) {
    if (isOpen() && chosen_ == devicesControllersTab && now - refreshedAt_ >= controllerRefresh) {
        refresh();
    }
}

void DevicesController::readScreens() {
    shownScreens_ = screens_ != nullptr ? screens_->read() : std::nullopt;
    refresh();
}

void DevicesController::refuse(const std::string& reason) {
    if (!reason.empty()) {
        hooks_.say(ui::sentence(reason), true);
    }
}

std::string DevicesController::disconnect(const host::BluetoothDevice& device) {
    // The session's list, which holds `device`, is replaced as the change starts.
    const std::string name = device.name;
    std::string refused = bluetooth_->disconnect(device);
    if (refused.empty()) {
        disconnecting_.push_back(name);
    }
    return refused;
}

std::string DevicesController::disconnect(const device::XboxController& pad) {
    std::string refused = device::disconnect(pad);
    if (refused.empty()) {
        disconnecting_.push_back(pad.name);
        hooks_.say("Turning off " + pad.name + ".", false);
        refresh();
    }
    return refused;
}

std::string DevicesController::disconnectPad(const std::string& source) {
    const std::vector<ControllerStatus> pads = controllers_.controllers(Clock::now());
    const auto pad = std::ranges::find(pads, source, &ControllerStatus::id);
    if (pad == pads.end()) {
        return "That controller isn't connected.";
    }
    for (const device::XboxDongle& dongle : hooks_.xboxDongles()) {
        for (const device::XboxController& linked : dongle.controllers) {
            if (linked.name == pad->name) {
                return disconnect(linked);
            }
        }
    }
    if (bluetooth_ != nullptr && !pad->uniq.empty()) {
        if (const host::BluetoothDevice* device = bluetooth_->deviceOf(pad->uniq)) {
            return disconnect(*device);
        }
    }
    return pad->name + " is connected by cable, so it can't be disconnected from here.";
}

bool DevicesController::chosen(const std::string& name) {
    const auto found = std::ranges::find(disconnecting_, name);
    if (found == disconnecting_.end()) {
        return false;
    }
    disconnecting_.erase(found);
    return true;
}

void DevicesController::openPage(const std::string& id) {
    if (id.starts_with(installGamesPrefix)) {
        hooks_.openInstallGames(id.substr(std::string_view{installGamesPrefix}.size()));
    }
}

void DevicesController::run(const std::string& id, int step) {
    if (id.starts_with(sourcePrefix)) {
        refuse(outputs_.chooseSource(id.substr(std::string_view{sourcePrefix}.size())));
    } else if (system_ != nullptr && !RingLightSettings::owns(id) && SystemControls::owns(id)) {
        system_->run(id, step);
        refresh();
    } else if (RingLightSettings::owns(id)) {
        lights_.run(id, step);
    } else if (PadCalibrationFlow::owns(id)) {
        calibration_.run(id, controllers_.controllers(Clock::now()));
    } else if (GyroCalibration::owns(id)) {
        gyro_.run(id, controllers_.controllers(Clock::now()), Clock::now());
    } else if (id.starts_with(joyConSplitPrefix)) {
        hooks_.joinJoyCons(id.substr(std::string_view{joyConSplitPrefix}.size()), false);
    } else if (id.starts_with(joyConJoinPrefix)) {
        hooks_.joinJoyCons(id.substr(std::string_view{joyConJoinPrefix}.size()), true);
    } else if (id.starts_with(padUpPrefix)) {
        hooks_.movePadUp(id.substr(std::string_view{padUpPrefix}.size()));
    } else if (id == remapId) {
        hooks_.openSettings("controls");
    } else if (id == interfaceSoundsId) {
        hooks_.openSettings("audio");
    } else if (id == disconnectId) {
        refuse(disconnectPad(controllers_.lastPressed()));
    } else if (id.starts_with("wifi")) {
        runWifi(id);
    } else if (id.starts_with("bluetooth") || id.starts_with(devicePrefix)) {
        runBluetooth(id);
    } else if (id.starts_with(pairPrefix) || id.starts_with(poweroffPrefix)) {
        runXbox(id);
    } else if (id == followId) {
        refuse(screenSound_.choose({}));
    } else if (id.starts_with(screenSinkPrefix)) {
        refuse(screenSound_.choose(id.substr(std::string_view{screenSinkPrefix}.size())));
    } else if (id.starts_with(sinkPrefix)) {
        refuse(outputs_.choose(id.substr(std::string_view{sinkPrefix}.size())));
    } else if (id.starts_with(screenPrefix) && screens_ != nullptr) {
        refuse(screens_->use(id.substr(std::string_view{screenPrefix}.size())));
        readScreens();
    }
}

void DevicesController::setLevel(const std::string& id, int level) {
    if (id.starts_with(sinkLevelPrefix)) {
        refuse(outputs_.setSinkPercent(id.substr(std::string_view{sinkLevelPrefix}.size()), level));
    } else if (id.starts_with(sourceLevelPrefix)) {
        refuse(outputs_.setSourcePercent(id.substr(std::string_view{sourceLevelPrefix}.size()),
                                         level));
    } else if (system_ != nullptr && !RingLightSettings::owns(id) && SystemControls::owns(id)) {
        system_->setLevel(id, level);
        refresh();
    } else {
        lights_.setLevel(id, level);
    }
}

void DevicesController::runBluetooth(const std::string& id) {
    if (bluetooth_ == nullptr) {
        return;
    }
    if (id == "bluetooth.power") {
        const host::BluetoothAdapter* adapter =
            bluetooth_->state().adapter ? &*bluetooth_->state().adapter : nullptr;
        refuse(bluetooth_->setPowered(adapter == nullptr || !adapter->powered));
    } else if (id == "bluetooth.rescan") {
        refuse(bluetooth_->restartScan());
    } else if (const host::BluetoothDevice* device = deviceOf(id)) {
        if (!device->paired) {
            refuse(bluetooth_->pair(*device));
        } else if (device->connected) {
            refuse(disconnect(*device));
        } else {
            refuse(bluetooth_->connect(*device));
        }
    }
}

void DevicesController::runWifi(const std::string& id) {
    if (wifi_ == nullptr) {
        return;
    }
    if (id == wifiPowerId) {
        refuse(wifi_->setEnabled(!wifi_->state().enabled));
    } else if (id == wifiRescanId) {
        wifi_->readSoon();
    } else if (id == wifiNetworksId) {
        if (hooks_.openWifi) {
            hooks_.openWifi();
        } else {
            openAt(devicesWifiTab, {});
        }
    } else if (const host::WifiNetwork* network = networkOf(id)) {
        if (network->connected) {
            refuse(wifi_->disconnect());
        } else if (!network->saved.empty() || !network->secured) {
            refuse(wifi_->connect(*network, {}));
        } else if (keyboard_ == nullptr) {
            refuse("Its password can't be typed here");
        } else {
            askPassword(*network);
        }
    }
}

void DevicesController::askPassword(const host::WifiNetwork& network) {
    password_.clear();
    passwordFor_ = network.ssid;
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<ui::EntryScreen>(
        ui::Entry{.id = passwordCardId,
                  .title = "Connect to " + network.ssid,
                  .note = network.wep ? "Type the network's WEP key." : "Type the Wi-Fi password.",
                  .label = "Password",
                  .placeholder = {},
                  .secret = true,
                  .mostBytes = longestPassword,
                  .text = [this]() -> const std::string& {
                      return password_;
                  },
                  .changed =
                      [this](std::string text) {
                          password_ = std::move(text);
                      },
                  .submitted =
                      [this, wep = network.wep] {
                          if (!wep && password_.size() < shortestPassword) {
                              hooks_.say("A Wi-Fi password has at least 8 characters.", true);
                              return;
                          }
                          closePassword();
                          const host::WifiNetwork* chosen = networkOf(networkPrefix + passwordFor_);
                          if (chosen == nullptr) {
                              refuse(passwordFor_ + " is out of reach now");
                          } else {
                              refuse(wifi_->connect(*chosen, password_));
                          }
                          password_.clear();
                      },
                  .cancelled =
                      [this] {
                          closePassword();
                          password_.clear();
                      }}));
    keyboard_->open();
}

void DevicesController::closePassword() {
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id() == passwordCardId) {
            sounds_.play(audio::Effect::Close);
            navigator_.closeFrom(*screen);
            return;
        }
    }
}

void DevicesController::readDongles() {
    std::vector<device::XboxDongle> now = hooks_.xboxDongles();
    for (const device::XboxDongle& before : dongles_) {
        const auto after = std::ranges::find(now, before.id, &device::XboxDongle::id);
        if (!before.pairing || after == now.end() || after->pairing) {
            continue;
        }
        if (after->controllers.size() > before.controllers.size()) {
            hooks_.say("Paired " + after->controllers.back().name, false);
        } else {
            hooks_.say("Pairing ended: no controller joined", false);
        }
    }
    dongles_ = std::move(now);
}

void DevicesController::runXbox(const std::string& id) {
    for (const device::XboxDongle& dongle : hooks_.xboxDongles()) {
        if (id == pairPrefix + dongle.id) {
            if (const std::string why = device::setPairing(dongle, !dongle.pairing); !why.empty()) {
                refuse(why);
                return;
            }
            if (!dongle.pairing) {
                hooks_.say("Pairing: hold the pair button on the controller", false);
            }
            // Pairing the player stopped is not a pairing that ended by itself.
            dongles_ = hooks_.xboxDongles();
            refresh();
            return;
        }
        for (const device::XboxController& pad : dongle.controllers) {
            if (id == poweroffId(dongle, pad)) {
                refuse(disconnect(pad));
                return;
            }
        }
    }
}

void DevicesController::secondary(const std::string& id) {
    if (PadCalibrationFlow::owns(id)) {
        calibration_.reset(id, controllers_.controllers(Clock::now()));
        return;
    }
    if (GyroCalibration::owns(id)) {
        gyro_.reset(id, controllers_.controllers(Clock::now()));
        return;
    }
    if (const host::WifiNetwork* network = networkOf(id); network != nullptr) {
        if (network->saved.empty()) {
            return;
        }
        navigator_.push(gpu2d::ui::confirm("Forget " + network->ssid + "?",
                                           "Its password has to be typed again before it "
                                           "connects.",
                                           "Forget", [this, id = id] {
                                               if (const host::WifiNetwork* gone = networkOf(id)) {
                                                   refuse(wifi_->forget(*gone));
                                               }
                                           }));
        return;
    }
    const host::BluetoothDevice* device = deviceOf(id);
    if (device == nullptr || !device->paired) {
        return;
    }
    navigator_.push(gpu2d::ui::confirm("Forget " + device->name + "?",
                                       "It has to be paired again before it connects.", "Forget",
                                       [this, id = id] {
                                           if (const host::BluetoothDevice* gone = deviceOf(id)) {
                                               refuse(bluetooth_->forget(*gone));
                                           }
                                       }));
}

} // namespace opensu::app
