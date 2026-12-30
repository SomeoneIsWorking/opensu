#include "devices_controller.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <memory>
#include <string>
#include <utility>

#include "gpu2d/ui/screen.hpp"
#include "ui/entry_screen.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

using ui::RowKind;
using ui::SettingsRow;

constexpr const char* networkPrefix = "wifi:";
constexpr const char* wifiPowerId = "wifi.power";
constexpr const char* wifiNetworksId = "wifi.networks";
constexpr const char* wifiRescanId = "wifi.rescan";
constexpr const char* wifiSteadyId = "wifi.steady";
constexpr const char* passwordCardId = "devices/wifi/password";
/// The longest WPA password, and the shortest.
constexpr std::size_t longestPassword = 63;
constexpr std::size_t shortestPassword = 8;
constexpr const char* devicePrefix = "bt:";
constexpr const char* padPrefix = "pad:";
constexpr const char* sinkPrefix = "sink:";
constexpr const char* screenSinkPrefix = "screenSink:";
constexpr const char* sourcePrefix = "source:";
constexpr const char* sinkLevelPrefix = "level.sink:";
constexpr const char* sourceLevelPrefix = "level.source:";
constexpr const char* followId = "audio.follow";
constexpr const char* screenPrefix = "screen:";
constexpr const char* resolutionId = "resolution";
constexpr const char* joyConSplitPrefix = "joycons.split:";
constexpr const char* joyConJoinPrefix = "joycons.join:";
constexpr const char* padPlayerPrefix = "pads.player:";
constexpr const char* padVibrationPrefix = "pads.vibration:";
constexpr const char* padColourPrefix = "pads.colour:";
constexpr const char* padIdentifyPrefix = "pads.identify:";
constexpr const char* padDisconnectPrefix = "pads.disconnect:";
/// A pad's page; its row on Controllers opens it.
constexpr std::string_view padPagePrefix = "controller:";
constexpr int vibrationStep = 10;
constexpr const char* disconnectId = "pads.disconnect";
constexpr const char* noPadId = "pads.none";
constexpr const char* pairPrefix = "xbox.pair:";
constexpr const char* poweroffPrefix = "xbox.off:";
constexpr const char* bluetoothRowPrefix = "bluetooth.";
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

/// Each Xbox wireless adapter's row, then the rows of its controllers that are not among `pads`,
/// which have a page of their own.
void addXboxRows(std::vector<SettingsRow>& rows, const std::vector<device::XboxDongle>& dongles,
                 std::span<const ControllerStatus> pads) {
    for (const device::XboxDongle& dongle : dongles) {
        const auto [note, verb] = dongleWords(dongle);
        const bool acts = dongle.health == device::DongleHealth::Working && dongle.controllable;
        rows.push_back(ui::makeRow(pairPrefix + dongle.id, acts ? RowKind::Action : RowKind::Info,
                                   "Xbox wireless adapter", note, verb));
        if (dongle.health != device::DongleHealth::Working) {
            continue;
        }
        for (const device::XboxController& pad : dongle.controllers) {
            if (std::ranges::find(pads, pad.name, &ControllerStatus::name) != pads.end()) {
                continue;
            }
            rows.push_back(ui::makeRow(poweroffId(dongle, pad), RowKind::Action, pad.name,
                                       "On the Xbox wireless adapter", "Disconnect"));
        }
    }
}

/// The buttons of `held` by name; empty for none.
std::string heldNames(const std::vector<gamepad::Button>& held,
                      std::span<const gamepad::BackButton> back) {
    std::vector<std::string> names;
    names.reserve(held.size());
    for (const gamepad::Button button : held) {
        const auto named = std::ranges::find(back, button, &gamepad::BackButton::button);
        names.emplace_back(named != back.end() ? named->name : gamepad::prompt(button));
    }
    return joined(names, "  ");
}

std::string heldText(const std::vector<gamepad::Button>& held,
                     std::span<const gamepad::BackButton> back) {
    return held.empty() ? "Press a button" : heldNames(held, back);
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

/// The choice of `pad`'s player number among `count` pads.
SettingsRow playerRow(const ControllerStatus& pad, std::size_t count) {
    ui::Options options;
    for (std::size_t player = 1; player <= count; ++player) {
        options.labels.push_back("Player " + std::to_string(player));
    }
    options.chosen = pad.player - 1;
    return ui::makeChoice(padPlayerPrefix + pad.id, "Player number",
                          "Kept for the next time it connects. A running game takes it at once",
                          std::move(options));
}

/// The choice of `pad`'s colour, `now` chosen.
SettingsRow colourRow(const ControllerStatus& pad, const std::string& now) {
    ui::Options options;
    for (const ui::PadColour& colour : ui::padColours()) {
        if (colour.key == now) {
            options.chosen = options.labels.size();
        }
        options.labels.emplace_back(colour.label);
    }
    return ui::makeChoice(padColourPrefix + pad.id, "Colour",
                          "Stays with this controller, to tell it from another like it",
                          std::move(options));
}

} // namespace

bool DevicesController::showsWifi() const {
    return wifi_ != nullptr && shows(devicesWifiPage);
}

std::optional<device::WifiStatus> DevicesController::wifiStatus() const {
    return wifi_ != nullptr ? wifi_->status() : std::nullopt;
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
    return bluetooth_ != nullptr && shows(devicesBluetoothPage);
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

std::optional<std::vector<SettingsRow>> DevicesController::rows(std::string_view page) const {
    if (page == devicesWifiPage) {
        const bool runs = wifi_ != nullptr && (!wifi_->known() || wifi_->available());
        return runs ? std::optional{wifiPage()} : std::nullopt;
    }
    if (page == devicesBluetoothPage) {
        return bluetooth_ != nullptr ? std::optional{bluetoothPage()} : std::nullopt;
    }
    if (page == devicesControllersPage) {
        return controllersPage();
    }
    if (page == devicesAudioPage) {
        return audioPage();
    }
    if (page == devicesDisplayPage) {
        return displayPage();
    }
    if (page == devicesPairedPage && hooks_.pairedDevices) {
        const std::vector<PairedDevice> paired = hooks_.pairedDevices();
        return paired.empty() ? std::nullopt : std::optional{pairedPage(paired)};
    }
    return std::nullopt;
}

bool DevicesController::owns(const std::string& id) {
    constexpr std::array prefixes{
        networkPrefix,     "wifi.",           bluetoothRowPrefix,  devicePrefix,
        padPrefix,         joyConSplitPrefix, padPlayerPrefix,     padVibrationPrefix,
        padColourPrefix,   padIdentifyPrefix, padDisconnectPrefix, joyConJoinPrefix,
        pairPrefix,        poweroffPrefix,    sinkPrefix,          screenSinkPrefix,
        sourcePrefix,      sinkLevelPrefix,   sourceLevelPrefix,   screenPrefix,
        installGamesPrefix};
    return id == disconnectId || id == followId || PadCalibrationFlow::owns(id) ||
           GyroCalibration::owns(id) || std::ranges::any_of(prefixes, [&id](const char* prefix) {
               return id.starts_with(prefix);
           });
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

std::vector<SettingsRow> DevicesController::wifiPage() const {
    std::vector<SettingsRow> rows;
    if (!wifi_->known()) {
        rows.push_back(wifiCheckingRow());
        return rows;
    }
    const host::WifiState& state = wifi_->state();
    rows.push_back(wifiPowerRow(state));
    if (!wifi_->busyWith().empty()) {
        rows.push_back(ui::makeRow("wifi.busy", RowKind::Info, wifi_->busyWith(),
                                   "NetworkManager is working on it", "Please wait"));
    }
    if (const std::string joining = wifi_->joining(); !joining.empty()) {
        rows.push_back(ui::makeRow("wifi.joining", RowKind::Info, "Connecting to " + joining,
                                   "NetworkManager is joining it", "Please wait"));
    }
    if (!state.enabled) {
        return rows;
    }
    rows.push_back(ui::makeRow(wifiRescanId, RowKind::Action, "Look for networks again",
                               "Networks nearby show as they are found", "Look again"));
    if (rootHelper_ != nullptr && !rootHelper_->installed()) {
        const std::string blocker = rootHelper_->installBlocker();
        rows.push_back(ui::makeRow(
            wifiSteadyId, blocker.empty() ? RowKind::Action : RowKind::Info,
            "Keep Wi-Fi steady during remote play",
            blocker.empty() ? "Stops it looking for other networks while a game streams, which "
                              "makes the picture stall. Asks for your password once"
                            : blocker,
            blocker.empty() ? "Allow" : ""));
    }
    if (state.networks.empty()) {
        rows.push_back(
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
            row.secondaryConfirm = "Its password has to be typed again before it connects.";
        }
        rows.push_back(std::move(row));
    }
    return rows;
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

std::vector<SettingsRow> DevicesController::bluetoothPage() const {
    std::vector<SettingsRow> rows;
    const host::BluetoothState& state = bluetooth_->state();
    if (!bluetooth_->known()) {
        rows.push_back(checkingRow());
        return rows;
    }
    if (!state.adapter) {
        rows.push_back(ui::makeRow("bluetooth.unavailable", RowKind::Info, "Bluetooth",
                                   state.unavailable, "Not available"));
        return rows;
    }
    const host::BluetoothAdapter& adapter = *state.adapter;
    rows.push_back(powerRow(adapter));
    if (!bluetooth_->busyWith().empty()) {
        rows.push_back(ui::makeRow("bluetooth.busy", RowKind::Info, bluetooth_->busyWith(),
                                   "BlueZ is working on it", "Please wait"));
    }
    if (!adapter.powered) {
        return rows;
    }
    const std::string& refused = bluetooth_->scanRefusal();
    rows.push_back(ui::makeRow("bluetooth.scan", RowKind::Info, "Scanning for devices",
                               refused.empty() ? "Put the device in pairing mode" : refused,
                               bluetooth_->scanning() ? "Scanning"
                               : refused.empty()      ? "Starting"
                                                      : "Not scanning"));
    rows.push_back(ui::makeRow("bluetooth.rescan", RowKind::Action, "Restart scanning",
                               "When the scan seems stuck", "Restart"));
    if (state.devices.empty()) {
        rows.push_back(
            ui::makeRow("bluetooth.none", RowKind::Info, "No devices yet", "Scan to find one", ""));
    }
    for (const host::BluetoothDevice& device : state.devices) {
        ui::SettingsRow row = ui::makeRow(devicePrefix + device.path, RowKind::Action, device.name,
                                          deviceNote(device), deviceVerb(device));
        if (device.paired) {
            row.secondary = "Forget";
            row.secondaryConfirm = "It has to be paired again before it connects.";
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

std::vector<SettingsRow> DevicesController::padRows() const {
    std::vector<SettingsRow> rows;
    const std::vector<ControllerStatus> pads = controllers_.controllers(Clock::now());
    if (pads.empty()) {
        rows.push_back(ui::makeRow(noPadId, RowKind::Info, "No controller connected",
                                   "Plug one in, or pair it in Settings › Devices › Bluetooth",
                                   ""));
    }
    for (const ControllerStatus& pad : pads) {
        rows.push_back(padRow(pad, backButtons_));
    }
    return rows;
}

std::vector<SettingsRow> DevicesController::controllersPage() const {
    std::vector<SettingsRow> rows;
    const std::vector<ControllerStatus> pads = controllers_.controllers(Clock::now());
    if (pads.empty()) {
        rows = padRows();
    }
    for (const ControllerStatus& pad : pads) {
        rows.push_back(cardOf(pad, std::string{padPagePrefix} + pad.id, RowKind::Page));
        if (hooks_.padChoices) {
            rows.back().secondary = "Identify";
        }
    }
    std::vector<SettingsRow> others;
    addWiiRemoteRows(others, wiiRemotes_);
    addXboxRows(others, dongles_, pads);
    if (!others.empty()) {
        rows.push_back(ui::makeHeading("Adapters and Wii Remotes"));
        std::ranges::move(others, std::back_inserter(rows));
    }
    return rows;
}

SettingsRow DevicesController::cardOf(const ControllerStatus& pad, std::string id,
                                      RowKind kind) const {
    SettingsRow row = ui::makeRow(std::move(id), kind, pad.name, linkOf(pad), {});
    row.pad = ui::PadFacts{.make = ui::padMake(pad.name, pad.joyCons, pad.builtIn),
                           .colour = hooks_.padChoices ? hooks_.padChoices->colour(pad.calibration)
                                                       : std::string{},
                           .player = pad.player,
                           .battery = pad.battery,
                           .held = heldNames(pad.held, backButtons_)};
    return row;
}

bool DevicesController::isPadPage(std::string_view id) {
    return id.starts_with(padPagePrefix);
}

ui::SettingsCategory DevicesController::padPage(const std::string& id) const {
    const std::vector<ControllerStatus> pads = controllers_.controllers(Clock::now());
    const auto found =
        std::ranges::find(pads, id.substr(padPagePrefix.size()), &ControllerStatus::id);
    if (found == pads.end()) {
        return {id, "", {ui::makeRow(noPadId, RowKind::Info, "Not connected", "", "")}};
    }
    const ControllerStatus& pad = *found;
    ui::SettingsCategory page{id, pad.name, {cardOf(pad, padPrefix + pad.id, RowKind::Info)}};
    if (hooks_.padChoices) {
        if (pads.size() > 1) {
            page.rows.push_back(playerRow(pad, pads.size()));
        }
        page.rows.push_back(colourRow(pad, hooks_.padChoices->colour(pad.calibration)));
        page.rows.push_back(ui::makeRow(padIdentifyPrefix + pad.id, RowKind::Action, "Identify",
                                        "Vibrates this controller", "Vibrate"));
        page.rows.push_back(
            ui::makeSlider(padVibrationPrefix + pad.id, "Vibration strength",
                           "In every game. Vibrates while it is set; 0% turns it off",
                           ui::SliderRange{hooks_.padChoices->vibration(pad.calibration), 0, 100,
                                           vibrationStep, "%"}));
    }
    if (std::optional<SettingsRow> joyCons = joyConRow(pad, pads)) {
        page.rows.push_back(std::move(*joyCons));
    }
    std::ranges::move(calibration_.rows(pad), std::back_inserter(page.rows));
    if (std::optional<SettingsRow> gyro = gyro_.row(pad)) {
        page.rows.push_back(std::move(*gyro));
    }
    if (const Wireless link = wirelessOf(pad, dongles_);
        link.bluetooth != nullptr || link.xbox != nullptr) {
        page.rows.push_back(ui::makeRow(padDisconnectPrefix + pad.id, RowKind::Action, "Disconnect",
                                        linkOf(pad), "Disconnect"));
    }
    for (SettingsRow& row : page.rows) {
        row.pinnable = false;
    }
    return page;
}

DevicesController::Wireless
DevicesController::wirelessOf(const ControllerStatus& pad,
                              std::span<const device::XboxDongle> dongles) const {
    for (const device::XboxDongle& dongle : dongles) {
        const auto linked =
            std::ranges::find(dongle.controllers, pad.name, &device::XboxController::name);
        if (linked != dongle.controllers.end()) {
            return {.xbox = &*linked};
        }
    }
    if (bluetooth_ != nullptr && !pad.uniq.empty()) {
        return {.bluetooth = bluetooth_->deviceOf(pad.uniq)};
    }
    return {};
}

std::string DevicesController::linkOf(const ControllerStatus& pad) const {
    if (pad.builtIn) {
        return "Built in";
    }
    const Wireless link = wirelessOf(pad, dongles_);
    return link.xbox != nullptr        ? "Xbox wireless adapter"
           : link.bluetooth != nullptr ? "Bluetooth"
                                       : "USB";
}

std::vector<SettingsRow> DevicesController::audioPage() const {
    std::vector<SettingsRow> rows;
    if (const std::optional<ScreenSound::Reading>& reading = screenSound_.reading();
        reading && !reading->sinks.empty()) {
        const bool following = screenSound_.chosen().empty();
        const std::optional<audio::NamedSink> playing = screenSound_.target();
        rows.push_back(
            ui::makeRow("audio.screen", RowKind::Info, "Shown screen", screenSound_.summary(), ""));
        rows.push_back(ui::makeRow(followId, following ? RowKind::Info : RowKind::Action,
                                   "Follow the screen",
                                   "Sound plays where the picture is, or the system default "
                                   "while the screen has none",
                                   following ? "On" : "Use"));
        for (const audio::NamedSink& sink : reading->sinks) {
            const bool chosen = !following && playing && playing->sink == sink.sink;
            rows.push_back(ui::makeRow(screenSinkPrefix + sink.sink,
                                       chosen ? RowKind::Info : RowKind::Action, sink.description,
                                       {}, chosen ? "In use" : "Use"));
        }
        addInputsAndLevels(rows);
        return rows;
    }
    if (const std::string why = outputs_.unavailable(); !why.empty()) {
        rows.push_back(
            ui::makeRow("audio.missing", RowKind::Info, "Audio output", why, "Not available"));
        return rows;
    }
    if (outputs_.sinks().empty()) {
        rows.push_back(ui::makeRow("audio.none", RowKind::Info, "No output found",
                                   "The mixer lists none", ""));
    }
    for (const audio::AudioDevice& sink : outputs_.sinks()) {
        rows.push_back(ui::makeRow(sinkPrefix + sink.id,
                                   sink.isDefault ? RowKind::Info : RowKind::Action, sink.name, {},
                                   sink.isDefault ? "In use" : "Use"));
    }
    addInputsAndLevels(rows);
    return rows;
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

std::vector<SettingsRow> DevicesController::displayPage() const {
    std::vector<SettingsRow> rows;
    const bool choosable = shownScreens_ && !shownScreens_->empty();
    rows.push_back(ui::makeRow("output", RowKind::Info, "Output",
                               choosable ? "" : "Set by the session that runs " OPENSU_DISPLAY_NAME,
                               hooks_.output()));
    if (choosable) {
        for (const host::Screen& screen : *shownScreens_) {
            rows.push_back(ui::makeRow(screenPrefix + screen.id,
                                       screen.inUse ? RowKind::Info : RowKind::Action, screen.name,
                                       screen.mode, screen.inUse ? "In use" : "Use"));
        }
    }
    if (resolution_ != nullptr) {
        if (std::optional<SettingsRow> row = resolution_->row(resolutionId)) {
            rows.push_back(std::move(*row));
        }
    }
    if (tv_ != nullptr) {
        std::ranges::move(tv_->rows(), std::back_inserter(rows));
    }
    return rows;
}

std::vector<SettingsRow> DevicesController::pairedPage(const std::vector<PairedDevice>& devices) {
    std::vector<SettingsRow> rows;
    for (const PairedDevice& device : devices) {
        rows.push_back(ui::makeHeading(device.name));
        const std::string id = installGamesPrefix + device.id;
        if (!device.inReach) {
            rows.push_back(ui::makeRow(id, RowKind::Info, "Install games",
                                       "It can't be reached on this network now.", "Away"));
        } else if (!device.installs) {
            rows.push_back(
                ui::makeRow(id, RowKind::Info, "Install games",
                            "On " + device.name +
                                ", turn on control for this device in Settings › Network › LAN, or "
                                "update " OPENSU_DISPLAY_NAME " there.",
                            "Not allowed"));
        } else {
            rows.push_back(ui::makePage(
                id, "Install games", "Pick one here; it downloads on " + device.name + ".",
                device.games ? std::to_string(*device.games) + " to install" : "Reading"));
        }
    }
    return rows;
}

void DevicesController::read() {
    outputs_.refresh();
    readScreens();
    readPlugged();
}

void DevicesController::tick(Clock::time_point now) {
    if (std::string shown = hooks_.shown(); shown != shown_) {
        shown_ = std::move(shown);
        // What has no owner to follow, or is read on no timer, is read as its page is reached.
        if (shows(devicesAudioPage)) {
            outputs_.refresh();
        } else if (shows(devicesDisplayPage)) {
            readScreens();
            if (tv_ != nullptr) {
                tv_->read();
            }
        } else if (showsWifi()) {
            wifi_->readSoon();
        } else if (showsBluetooth()) {
            bluetooth_->readSoon();
        }
    }
    if (shows(devicesControllersPage) && now - pluggedReadAt_ >= controllerRefresh) {
        pluggedReadAt_ = now;
        readPlugged();
    }
}

void DevicesController::readScreens() {
    shownScreens_ = screens_ != nullptr ? screens_->read() : std::nullopt;
    hooks_.changed(devicesDisplayPage);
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
        hooks_.changed(devicesControllersPage);
    }
    return refused;
}

std::string DevicesController::disconnectPad(const std::string& source) {
    const std::vector<ControllerStatus> pads = controllers_.controllers(Clock::now());
    const auto pad = std::ranges::find(pads, source, &ControllerStatus::id);
    if (pad == pads.end()) {
        return "That controller isn't connected.";
    }
    const std::vector<device::XboxDongle> dongles = hooks_.xboxDongles();
    const Wireless link = wirelessOf(*pad, dongles);
    if (link.xbox != nullptr) {
        return disconnect(*link.xbox);
    }
    if (link.bluetooth != nullptr) {
        return disconnect(*link.bluetooth);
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
    } else if (PadCalibrationFlow::owns(id)) {
        calibration_.run(id, controllers_.controllers(Clock::now()));
    } else if (GyroCalibration::owns(id)) {
        gyro_.run(id, controllers_.controllers(Clock::now()), Clock::now());
    } else if (id.starts_with(joyConSplitPrefix)) {
        hooks_.joinJoyCons(id.substr(std::string_view{joyConSplitPrefix}.size()), false);
    } else if (id.starts_with(joyConJoinPrefix)) {
        hooks_.joinJoyCons(id.substr(std::string_view{joyConJoinPrefix}.size()), true);
    } else if (id.starts_with(padPlayerPrefix)) {
        setPlayer(id.substr(std::string_view{padPlayerPrefix}.size()), step);
    } else if (id.starts_with(padColourPrefix)) {
        setColour(id.substr(std::string_view{padColourPrefix}.size()), step);
    } else if (id.starts_with(padIdentifyPrefix)) {
        identify(id.substr(std::string_view{padIdentifyPrefix}.size()));
    } else if (id.starts_with(padDisconnectPrefix)) {
        refuse(disconnectPad(id.substr(std::string_view{padDisconnectPrefix}.size())));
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
    } else if (id == resolutionId && resolution_ != nullptr) {
        resolution_->choose(step, Clock::now());
        hooks_.changed(devicesDisplayPage);
    } else if (TvControls::owns(id) && tv_ != nullptr) {
        tv_->run(id, step);
    }
}

void DevicesController::setPlayer(const std::string& id, int step) {
    const std::vector<ControllerStatus> pads = controllers_.controllers(Clock::now());
    const auto pad = std::ranges::find(pads, id, &ControllerStatus::id);
    if (pad == pads.end() || !hooks_.padChoices) {
        return;
    }
    std::vector<std::size_t> players;
    players.reserve(pads.size());
    for (const ControllerStatus& each : pads) {
        players.push_back(each.player);
    }
    hooks_.padChoices->setPlayer(id, ui::stepped(players, pad->player, step));
}

void DevicesController::setColour(const std::string& id, int step) {
    const std::vector<ControllerStatus> pads = controllers_.controllers(Clock::now());
    const auto pad = std::ranges::find(pads, id, &ControllerStatus::id);
    if (pad == pads.end() || !hooks_.padChoices) {
        return;
    }
    std::vector<std::string> keys;
    keys.reserve(ui::padColours().size());
    for (const ui::PadColour& colour : ui::padColours()) {
        keys.emplace_back(colour.key);
    }
    hooks_.padChoices->setColour(
        pad->calibration, ui::stepped(keys, hooks_.padChoices->colour(pad->calibration), step));
}

void DevicesController::identify(const std::string& id) {
    const std::vector<ControllerStatus> pads = controllers_.controllers(Clock::now());
    const auto pad = std::ranges::find(pads, id, &ControllerStatus::id);
    if (pad == pads.end() || !hooks_.padChoices) {
        return;
    }
    if (hooks_.padChoices->vibration(pad->calibration) == 0) {
        refuse(pad->name + " does not vibrate: its vibration strength is 0%.");
        return;
    }
    hooks_.padChoices->shake(id);
}

void DevicesController::setLevel(const std::string& id, int level) {
    if (id.starts_with(padVibrationPrefix)) {
        const std::vector<ControllerStatus> pads = controllers_.controllers(Clock::now());
        const auto pad = std::ranges::find(
            pads, id.substr(std::string_view{padVibrationPrefix}.size()), &ControllerStatus::id);
        if (pad != pads.end() && hooks_.padChoices) {
            hooks_.padChoices->setVibration(pad->calibration, level);
            hooks_.padChoices->shake(pad->id);
        }
    } else if (id.starts_with(sinkLevelPrefix)) {
        refuse(outputs_.setSinkPercent(id.substr(std::string_view{sinkLevelPrefix}.size()), level));
    } else if (id.starts_with(sourceLevelPrefix)) {
        refuse(outputs_.setSourcePercent(id.substr(std::string_view{sourceLevelPrefix}.size()),
                                         level));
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
        hooks_.openWifi();
    } else if (id == wifiSteadyId) {
        if (hooks_.installRootHelper) {
            hooks_.installRootHelper();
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

void DevicesController::readPlugged() {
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
    wiiRemotes_ = hooks_.wiiRemotes();
    hooks_.changed(devicesControllersPage);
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
            hooks_.changed(devicesControllersPage);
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

void DevicesController::resetOrForget(const std::string& id) {
    if (isPadPage(id)) {
        identify(id.substr(padPagePrefix.size()));
        return;
    }
    if (PadCalibrationFlow::owns(id)) {
        calibration_.reset(id, controllers_.controllers(Clock::now()));
        return;
    }
    if (GyroCalibration::owns(id)) {
        gyro_.reset(id, controllers_.controllers(Clock::now()));
        return;
    }
    if (const host::WifiNetwork* network = networkOf(id); network != nullptr) {
        if (!network->saved.empty()) {
            refuse(wifi_->forget(*network));
        }
        return;
    }
    if (const host::BluetoothDevice* device = deviceOf(id); device != nullptr && device->paired) {
        refuse(bluetooth_->forget(*device));
    }
}

} // namespace opensu::app
