// The Devices screen on the interface toolkit, driven as the shell drives it: a tab per area,
// Wi-Fi's networks with the connected one first, joining, the password typed with the pad and as
// text, forgetting asked first, the switch and Quick settings' rows, Bluetooth actions through the
// session with forgetting asked first, the controllers' live button
// test, a DolphinBar's mode and Bluetooth Wii Remotes, the audio output choice (the default
// output, or a sink for the shown screen), and Back from the rows to the tabs, then out.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>

#include "devices_controller.hpp"
#include "gamepad/calibration_log.hpp"
#include "host_fakes.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using gpu2d::ui::Action;
using test::expect;

/// A panel and a TV, the panel in use.
class FakeScreens final : public opensu::host::Screens {
  public:
    std::optional<std::vector<opensu::host::Screen>> read() override {
        return screens;
    }
    std::string use(const std::string& id) override {
        for (opensu::host::Screen& screen : screens) {
            screen.inUse = screen.id == id;
        }
        return {};
    }

    std::vector<opensu::host::Screen> screens{
        {"eDP-1", "Built-in screen", "1920x1080 at 120 Hz", true},
        {"DP-2", "DisplayPort (DP-2)", "1920x1080 at 60 Hz", false}};
};

struct Rig {
    explicit Rig(bool withBluetooth = true, bool withWifi = false)
        : volume{std::make_unique<test::FakeMixer>()}, outputs{volume}, bluetooth{radio},
          roster{{[this] {
                      return pads;
                  },
                  [](const gamepad::PadInfo&) {
                      return std::optional{device::BatteryStatus{90, false}};
                  }}},
          preferences{settings::Store{std::filesystem::path{OPENSU_TEST_SCRATCH} /
                                      "devices_controller" / "settings.json"},
                      [](const std::string&) {
                      }},
          withWifi_{withWifi},
          controller{ui.navigator,
                     chrome,
                     {withBluetooth ? &bluetooth : nullptr, roster, outputs, screenSound, lights,
                      calibration, gyro, &screens, gamepad::allyBackButtons,
                      withWifi ? &wifi : nullptr, &keyboardPad},
                     sounds,
                     {[this](const std::string& text, bool) {
                          said.push_back(text);
                      },
                      [this](const std::string& category) {
                          calls.push_back(category);
                      },
                      [] {
                          return std::string{"1920 x 1080 at 60 Hz"};
                      },
                      [this] {
                          return wiiRemotes;
                      },
                      [this] {
                          return device::findXboxDongles(usb);
                      },
                      [this] {
                          controller.openAt("wifi", {});
                      },
                      [this] {
                          return paired;
                      },
                      [this](const std::string& id) {
                          calls.push_back("install games on " + id);
                      },
                      {},
                      [this](const std::string& id) {
                          movedUp.push_back(id);
                      }}} {
        std::filesystem::remove_all(usb.devices);
        std::filesystem::create_directories(usb.devices);
        std::filesystem::remove_all(usb.drivers);
        radio.state = test::pairedPadAndHeadset();
        radioWifi.state = test::onHomeWifi();
        keyboard.setStyle(input::KeyboardStyle::Regular);
        pads = {{"/dev/input/event5", "Pro Pad", "aa", "Pro Pad aa"}};
        controller.follow(wifi.observed());
        controller.follow(bluetooth.observed());
        controller.follow(preferences.observed());
        controller.follow(lights.helper());
        controller.follow(outputs.observed());
        controller.follow(screenSound.observed());
        controller.follow(roster.held(), [this] {
            return controller.chosen() == app::devicesControllersTab
                       ? roster.held().get()
                       : app::ControllerRoster::Held{};
        });
    }

    /// Lets the session finish what it started and shows the result.
    void settle() {
        for (int attempt = 0; attempt < 2000; ++attempt) {
            bluetooth.poll(app::BluetoothSession::Clock::now(),
                           controller.showsBluetooth() ? app::BluetoothInterest::Scan
                                                       : app::BluetoothInterest::State);
            if (withWifi_) {
                wifi.poll(app::WifiSession::Clock::now(), controller.showsWifi()
                                                              ? app::WifiInterest::Page
                                                              : app::WifiInterest::State);
            }
            const bool wifiSettled = !withWifi_ || (wifi.known() && wifi.busyWith().empty());
            if (bluetooth.known() && bluetooth.busyWith().empty() && wifiSettled && attempt > 5) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds{1});
        }
        ui.frame(1.0);
    }
    /// The next look at what is read from the system's files, the Controllers tab showing.
    void later() {
        controller.tick(app::DevicesController::Clock::now() +
                        app::DevicesController::controllerRefresh);
    }
    void press(Action action) {
        ui.navigator.act(action);
        ui.frame(1.0);
    }
    /// Opens the screen and moves down the tabs to `tab`.
    void openOn(const std::string& tab) {
        controller.open();
        ui.frame(1.0);
        settle();
        for (int i = 0; i < 4 && controller.chosen() != tab; ++i) {
            press(Action::Down);
        }
        expect(controller.chosen() == tab, ("the tab " + tab).c_str());
    }
    /// Focuses row `id` and presses `action` on it.
    void on(const std::string& id, Action action) {
        expect(ui.navigator.focus(id), ("a row " + id).c_str());
        ui.frame(1.0);
        press(action);
    }
    [[nodiscard]] ui::SettingsRow row(const std::string& id) {
        for (const ui::SettingsCategory& tab : controller.tabs()) {
            for (const ui::SettingsRow& candidate : tab.rows) {
                if (candidate.id == id) {
                    return candidate;
                }
            }
        }
        expect(false, ("a row " + id).c_str());
        return {};
    }
    [[nodiscard]] const ui::SettingsCategory& shown() {
        for (const ui::SettingsCategory& tab : controller.tabs()) {
            if (tab.id == controller.chosen()) {
                return tab;
            }
        }
        return controller.tabs().front();
    }

    test::InterfaceRig ui;
    const ui::Chrome chrome{.width = 1280.0f};
    audio::SystemVolume volume;
    app::AudioDevices outputs;
    test::FakeBluetooth radio;
    app::BluetoothSession bluetooth;
    std::vector<gamepad::PadInfo> pads;
    device::WiiRemotes wiiRemotes;
    /// A fake sysfs for the Xbox adapters, empty until a check puts one there.
    device::UsbPlaces usb{
        .devices = std::filesystem::path{OPENSU_TEST_SCRATCH} / "devices_controller" / "usb",
        .drivers = std::filesystem::path{OPENSU_TEST_SCRATCH} / "devices_controller" / "drivers"};
    app::ControllerRoster roster;
    audio::SdlSoundPlayer sounds;
    std::vector<std::string> calls;
    std::vector<app::DevicesController::PairedDevice> paired;
    std::vector<std::string> movedUp;
    std::vector<std::string> said;
    app::Preferences preferences;
    app::RingLightSettings lights{preferences,
                                  std::nullopt,
                                  nullptr,
                                  {.refused =
                                       [](const std::string&) {
                                       },
                                   .allowColours =
                                       [] {
                                       }}};
    std::unique_ptr<gamepad::PadSource> padSource{
        gamepad::openPadSource({.hiddenInputs = std::filesystem::path{OPENSU_TEST_SCRATCH} /
                                                "devices_controller" / "pads"})};
    app::PadCalibrationFlow calibration{ui.navigator,
                                        preferences,
                                        *padSource,
                                        sounds,
                                        std::filesystem::path{OPENSU_TEST_SCRATCH} /
                                            "devices_controller" / "calibration",
                                        [this](const std::string& text, bool) {
                                            said.push_back(text);
                                        }};
    app::GyroCalibration gyro{preferences, *padSource, [this](const std::string& text, bool) {
                                  said.push_back(text);
                              }};
    FakeScreens screens;
    /// The screen openSU shows on; none until a check sets one.
    std::optional<display::DrmScreen> shownScreen;
    app::ScreenSound screenSound{
        [](const std::string&,
           const std::vector<std::string>& args) -> std::optional<audio::CommandOutput> {
            if (args.back() == "cards") {
                return audio::CommandOutput{0, "[]"};
            }
            return audio::CommandOutput{0, R"([{"name":"speakers","description":"Speakers"},
                       {"name":"headphones","description":"Headphones"}])"};
        },
        preferences,
        [this] {
            return shownScreen;
        }};
    test::FakeWifi radioWifi;
    app::WifiSession wifi{radioWifi};
    ui::OnScreenKeyboard keyboard;
    ui::TouchKeyboard touchKeyboard;
    const input::LastDevice device;
    app::KeyboardPad keyboardPad{keyboard, touchKeyboard, ui.navigator, device, sounds};
    bool withWifi_;
    app::DevicesController controller;
};

/// Opens the screen on its Wi-Fi tab and lets NetworkManager answer.
void openWifi(Rig& rig) {
    rig.controller.openAt("wifi", {});
    rig.ui.frame(1.0);
    rig.settle();
}

void opensAtARowOfAnotherTab() {
    Rig rig{true, true};
    openWifi(rig);
    rig.controller.openAt("controllers", {});
    rig.ui.frame(1.0);
    rig.controller.openAt("audio", "sink:1");
    rig.ui.frame(1.1);
    expect(rig.controller.chosen() == "audio" && rig.ui.navigator.focused() == "tabs/audio",
           "a row that takes no focus leaves it on the tab shown");
    rig.controller.openAt("wifi", "wifi.power");
    rig.ui.frame(1.2);
    expect(rig.controller.chosen() == "wifi" && rig.ui.navigator.focused() == "wifi.power",
           "a row of another tab has the focus at once");
}

void joyConsSplitAndJoin() {
    Rig rig{true, true};
    const auto rowIds = [&rig] {
        rig.controller.openAt("controllers", {});
        rig.later();
        std::vector<std::string> ids;
        for (const ui::SettingsCategory& tab : rig.controller.tabs()) {
            for (const ui::SettingsRow& row : tab.rows) {
                if (row.id.starts_with("joycons.")) {
                    ids.push_back(row.id);
                }
            }
        }
        return ids;
    };
    using gamepad::JoyCons;
    rig.pads = {gamepad::PadInfo{
        .id = "l", .name = "Left", .uniq = {}, .calibration = {}, .joyCons = JoyCons::Half}};
    expect(rowIds().empty(), "a half alone has nothing to join");
    rig.pads.push_back(gamepad::PadInfo{
        .id = "r", .name = "Right", .uniq = {}, .calibration = {}, .joyCons = JoyCons::Half});
    expect(rowIds() == std::vector<std::string>{"joycons.join:l"}, "two halves can be joined");
    rig.controller.run("pads.up:r", 0);
    expect(rig.movedUp == std::vector<std::string>{"r"}, "the second pad can be made player 1");
    rig.pads = {gamepad::PadInfo{
        .id = "l", .name = "Left", .uniq = {}, .calibration = {}, .joyCons = JoyCons::Joined}};
    expect(rowIds() == std::vector<std::string>{"joycons.split:l"}, "a pair can be split");
}

void wifiListsTheNetworksConnectedFirst() {
    Rig rig{true, true};
    openWifi(rig);
    std::vector<std::string> labels;
    for (const ui::SettingsCategory& tab : rig.controller.tabs()) {
        labels.push_back(tab.label);
    }
    expect(labels ==
               std::vector<std::string>{"Wi-Fi", "Bluetooth", "Controllers", "Audio", "Display"},
           "Wi-Fi is a tab of its own, first");
    expect(rig.controller.showsWifi() && rig.radioWifi.log == std::vector<std::string>{"scan"},
           "its tab shows, and the radio looks for networks");
    const ui::SettingsRow power = rig.row("wifi.power");
    expect(power.label == "Wi-Fi" && power.note == "Connected to Home · Signal 56%",
           "the switch says where it is connected and how strongly");
    std::vector<std::string> networks;
    for (const ui::SettingsRow& row : rig.shown().rows) {
        if (row.id.starts_with("wifi:")) {
            networks.push_back(row.id);
        }
    }
    expect(networks ==
               std::vector<std::string>{"wifi:Home", "wifi:Cafe", "wifi:Attic", "wifi:Cottage"},
           "the connected network first");
    expect(rig.row("wifi:Home").note == "Connected · Signal 56% · Secured" &&
               rig.row("wifi:Home").value == "Disconnect" &&
               rig.row("wifi:Home").secondary == "Forget",
           "the connected network's row");
    expect(rig.row("wifi:Cafe").note == "Signal 70% · Open" &&
               rig.row("wifi:Cafe").value == "Connect" && rig.row("wifi:Cafe").secondary.empty(),
           "an open network's row");
    expect(rig.row("wifi:Cottage").note == "Saved · Out of reach · Secured" &&
               rig.row("wifi:Cottage").kind == ui::RowKind::Info &&
               rig.row("wifi:Cottage").secondary == "Forget",
           "a saved network out of reach can only be forgotten");
    expect(test::need(rig.controller.wifiStatus(), "a Wi-Fi status").percent == 56 &&
               rig.controller.wifiSummary() == "Connected to Home",
           "the status line's signal and Settings' summary");

    rig.radioWifi.log.clear();
    rig.on("wifi:Cafe", Action::Accept);
    rig.settle();
    expect(rig.radioWifi.log == std::vector<std::string>{"connect Cafe"},
           "an open network joins with no password asked");
    expect(rig.wifi.joining() == "Cafe" && rig.row("wifi.joining").label == "Connecting to Cafe",
           "the join shows while it runs");
}

void wifiAsksTheSecuredPassword() {
    Rig rig{true, true};
    openWifi(rig);
    rig.radioWifi.log.clear();
    rig.on("wifi:Attic", Action::Accept);
    rig.keyboardPad.follow(false);
    expect(rig.ui.navigator.top() != nullptr &&
               rig.ui.navigator.top()->id() == "devices/wifi/password" && rig.keyboardPad.isOpen(),
           "a secured network asks its password, with the on-screen keyboard up");
    rig.keyboardPad.act(gamepad::Button::A);
    rig.ui.frame(1.0);
    rig.keyboardPad.follow(false);
    rig.ui.navigator.text("hunter");
    rig.ui.frame(1.0);
    rig.press(Action::Submit);
    expect(rig.said.back() == "A Wi-Fi password has at least 8 characters." &&
               rig.radioWifi.log.empty() && rig.ui.navigator.top()->id() == "devices/wifi/password",
           "a password too short to be one is not sent");
    rig.ui.navigator.text("2");
    rig.ui.frame(1.0);
    rig.press(Action::Submit);
    rig.settle();
    expect(rig.radioWifi.log == std::vector<std::string>{"connect Attic with 1hunter2"},
           "typed as text and with the pad, the password joins the network");
    expect(rig.ui.navigator.top() == nullptr ||
               rig.ui.navigator.top()->id() != "devices/wifi/password",
           "the card closes");
}

void wifiForgettingAsksFirst() {
    Rig rig{true, true};
    openWifi(rig);
    rig.radioWifi.log.clear();
    rig.on("wifi:Home", Action::Secondary);
    expect(rig.radioWifi.log.empty() && rig.ui.navigator.top() != nullptr &&
               rig.ui.navigator.top()->id() == "dialog",
           "X asks first");
    rig.press(Action::Accept);
    rig.settle();
    expect(rig.radioWifi.log == std::vector<std::string>{"forget /nm/Settings/6"},
           "confirmed, its saved connection is deleted");
}

void wifiSwitchAndQuickSettingsRows() {
    Rig rig{true, true};
    rig.settle();
    const std::vector<ui::SettingsRow> rows = rig.controller.wifiRows();
    expect(rows.size() == 2 && rows[0].id == "wifi.power" && rows[1].id == "wifi.networks",
           "Quick settings gets the switch and the way to the networks");
    rig.controller.run("wifi.networks", 0);
    rig.ui.frame(1.0);
    expect(rig.controller.isOpen() && rig.controller.chosen() == "wifi",
           "which opens the Wi-Fi tab");
    rig.controller.run("wifi.power", 0);
    rig.settle();
    expect(rig.radioWifi.log.back() == "off" && rig.row("wifi.power").note == "Off" &&
               !rig.row("wifi.power").secondary.size(),
           "the switch turns Wi-Fi off");
    for (const ui::SettingsRow& row : rig.shown().rows) {
        expect(!row.id.starts_with("wifi:"), "no networks while Wi-Fi is off");
    }
    Rig without{true, false};
    expect(without.controller.wifiRows().empty() && !without.controller.wifiStatus() &&
               !without.controller.wifiSummary(),
           "no NetworkManager, no Wi-Fi rows");
}

void hasFourTabs() {
    Rig rig;
    rig.controller.open();
    rig.ui.frame(1.0);
    std::vector<std::string> labels;
    for (const ui::SettingsCategory& tab : rig.controller.tabs()) {
        labels.push_back(tab.label);
    }
    expect(labels == std::vector<std::string>{"Bluetooth", "Controllers", "Audio", "Display"},
           "the tabs");
    expect(rig.controller.tab() == "Bluetooth" && rig.controller.showsBluetooth() &&
               rig.ui.navigator.focused() == "tabs/bluetooth",
           "it opens on Bluetooth, which is then read");
    rig.controller.close();
    rig.ui.frame(1.0);
    expect(rig.controller.tab().empty() && !rig.controller.showsBluetooth(),
           "closed it has no tab");
}

void withoutBluetoothItsTabIsLeftOut() {
    Rig rig{false};
    rig.controller.open();
    rig.ui.frame(1.0);
    std::vector<std::string> labels;
    for (const ui::SettingsCategory& tab : rig.controller.tabs()) {
        labels.push_back(tab.label);
    }
    expect(labels == std::vector<std::string>{"Controllers", "Audio", "Display"},
           "no Bluetooth tab without a Bluetooth service");
    expect(rig.controller.tab() == "Controllers" && !rig.controller.showsBluetooth(),
           "it opens on Controllers");
    rig.controller.close();
}

void bluetoothActionsGoThroughTheSession() {
    Rig rig;
    rig.openOn("bluetooth");
    rig.radio.log.clear();
    expect(rig.row("bt:/d/buds").value == "Pair", "an unpaired device offers Pair");
    rig.on("bt:/d/buds", Action::Accept);
    rig.settle();
    expect(rig.radio.log.front() == "pair /d/buds", "A pairs it");
    expect(rig.row("bt:/d/buds").value == "Disconnect", "and it is connected after");
    expect(rig.row("bt:/d/pad").value == "Connect", "a paired device offers Connect");
    rig.on("bluetooth.power", Action::Accept);
    rig.settle();
    expect(!test::need(rig.radio.state.adapter, "an adapter").powered,
           "the power row switches the adapter off");
    expect(rig.radio.log.back() == "stop" && !rig.radio.state.scanning,
           "and the scan ends with it");
    expect(rig.shown().rows.size() == 1, "an adapter that is off lists no devices");
}

void bluetoothScansWhileItsTabShows() {
    Rig rig;
    rig.openOn("bluetooth");
    expect(rig.radio.log == std::vector<std::string>{"scan"}, "opening the tab starts a scan");
    expect(rig.row("bluetooth.scan").value == "Scanning",
           "the row says so with the change, before BlueZ is read again");
    rig.on("bluetooth.rescan", Action::Accept);
    rig.settle();
    expect(rig.radio.log == std::vector<std::string>{"scan", "stop", "scan"},
           "Restart scanning ends the scan and starts another");
    expect(rig.row("bluetooth.scan").value == "Scanning", "which shows at once");
    rig.controller.choose("controllers");
    rig.settle();
    expect(rig.radio.log.back() == "stop" && !rig.bluetooth.scanning(),
           "leaving the tab ends the scan");
    rig.controller.choose("bluetooth");
    rig.settle();
    rig.controller.close();
    rig.ui.frame(1.0);
    rig.settle();
    expect(rig.radio.log.back() == "stop" && !rig.bluetooth.scanning(), "so does closing the page");
}

void aScanThatCannotStartSaysWhyOnItsRow() {
    Rig rig;
    rig.radio.refusal = "scanning needs bluetoothctl (package bluez)";
    rig.openOn("bluetooth");
    rig.settle();
    expect(rig.radio.log == std::vector<std::string>{"scan"}, "it is tried once, not every frame");
    expect(rig.row("bluetooth.scan").value == "Not scanning" &&
               rig.row("bluetooth.scan").note == rig.radio.refusal,
           "the row carries the reason");
    expect(!rig.bluetooth.takeNotice(), "and no toast does");
}

void forgettingAsksFirst() {
    Rig rig;
    rig.openOn("bluetooth");
    expect(rig.row("bt:/d/pad").secondary == "Forget" && rig.row("bt:/d/buds").secondary.empty(),
           "only a paired device can be forgotten");
    rig.radio.log.clear();
    rig.on("bt:/d/pad", Action::Secondary);
    expect(rig.radio.log.empty() && rig.ui.navigator.top() != nullptr &&
               rig.ui.navigator.top()->id() == "dialog",
           "X asks first");
    rig.press(Action::Accept);
    rig.settle();
    expect(rig.radio.log == std::vector<std::string>{"remove /d/pad"},
           "confirmed, it is forgotten");
}

void aRefusalIsSaid() {
    Rig rig;
    rig.radio.refusal = "org.bluez.Error.Failed";
    rig.openOn("bluetooth");
    rig.on("bt:/d/pad", Action::Accept);
    rig.settle();
    expect(test::need(rig.bluetooth.takeNotice(), "a notice").error,
           "the session carries the reason to the player");
}

void controllersShowTheLiveButtonTest() {
    Rig rig;
    rig.openOn("controllers");
    const std::string id = "pad:/dev/input/event5";
    expect(rig.row(id).value == "Press a button" &&
               rig.row(id).note.find("90%") != std::string::npos,
           "name, player and battery");
    gamepad::Event event;
    event.kind = gamepad::Event::Kind::Button;
    event.button = gamepad::Button::A;
    event.pressed = true;
    event.source = "/dev/input/event5";
    rig.roster.note(event);
    expect(rig.row(id).value != "Press a button", "the held button shows");
    event.button = gamepad::Button::R4;
    rig.roster.note(event);
    expect(rig.row(id).value.find("M1") != std::string::npos &&
               rig.row(id).value.find("R4") == std::string::npos,
           "a back button shows by its maker's name");
    rig.on("pads.remap", Action::Accept);
    expect(rig.calls == std::vector<std::string>{"controls"}, "the remapping link opens");
    rig.calls.clear();
    rig.controller.openAt("audio", {});
    rig.on("audio.interface", Action::Accept);
    expect(rig.calls == std::vector<std::string>{"audio"},
           "Audio leads to the interface sounds' volume");
}

void padRowsAreTheControllersTabs() {
    Rig rig;
    std::vector<ui::SettingsRow> rows = rig.controller.padRows();
    expect(rows.size() == 1 && rows.front().id == "pad:/dev/input/event5" &&
               rows.front().note == "Player 1 · Battery 90%",
           "each pad with its player and battery");
    rig.pads.clear();
    rows = rig.controller.padRows();
    expect(rows.size() == 1 && rows.front().label == "No controller connected",
           "a row saying no pad is connected");
}

void theBluetoothSwitchStandsAlone() {
    Rig rig;
    std::vector<ui::SettingsRow> rows = rig.controller.bluetoothSwitch();
    expect(rows.size() == 1 && rows.front().id == "bluetooth.checking",
           "checking until BlueZ answers");
    rig.settle();
    rows = rig.controller.bluetoothSwitch();
    expect(rows.size() == 1 && rows.front().id == "bluetooth.power", "then the switch");
    const Rig without{false};
    expect(without.controller.bluetoothSwitch().empty(), "nothing without a Bluetooth service");
}

void aPadIsCalibratedFromItsRow() {
    Rig rig;
    rig.openOn("controllers");
    const std::string id = "calibrate:/dev/input/event5";
    expect(rig.row(id).value == "Open" && rig.row(id).secondary.empty() &&
               std::ranges::none_of(rig.controller.tabs()[1].rows,
                                    [](const ui::SettingsRow& row) {
                                        return row.id.starts_with("check:");
                                    }),
           "one row per pad opens the screen, with nothing to reset before a calibration");
    rig.on(id, Action::Accept);
    rig.ui.frame(2.0);
    expect(rig.ui.navigator.top() != nullptr && rig.ui.navigator.top()->id() == "pad.check" &&
               !rig.calibration.measuring(),
           "it shows the pad as games get it, measuring nothing");
    rig.on("pad.check.again", Action::Accept);
    expect(rig.calibration.measuring(), "Calibrate on it starts measuring");
    rig.calibration.service(app::PadCalibrationFlow::Clock::now());
    expect(!rig.calibration.measuring() && !rig.said.empty() &&
               rig.said.back().find("left before") != std::string::npos,
           "a pad the source no longer reads ends the measuring and says so");

    rig.openOn("controllers");
    rig.on(id, Action::Accept);
    rig.on("pad.check.again", Action::Accept);
    rig.calibration.next();
    rig.calibration.next();
    expect(rig.calibration.measuring(), "Next moves through the sticks and triggers steps");
    rig.calibration.next();
    expect(!rig.calibration.measuring() &&
               rig.said.back().find("Nothing was measured") != std::string::npos,
           "Done after the third step ends it, and with nothing swept says so");

    rig.openOn("controllers");
    rig.on(id, Action::Accept);
    rig.ui.frame(2.0);
    const gpu2d::ui::Screen* shown = rig.ui.navigator.top();
    expect(shown != nullptr && shown->id() == "pad.check", "the screen is up again");
    rig.ui.navigator.closeFrom(*shown);
    rig.ui.frame(2.0);
    rig.calibration.service(app::PadCalibrationFlow::Clock::now());
    rig.openOn("controllers");
    rig.on(id, Action::Accept);
    rig.ui.frame(2.0);
    expect(rig.ui.navigator.top() != nullptr && rig.ui.navigator.top()->id() == "pad.check",
           "closed from outside, it opens again");
}

void wiiRemotesSayWhatWiiGamesPlay() {
    Rig rig;
    rig.openOn("controllers");
    expect(std::ranges::none_of(rig.controller.tabs()[1].rows,
                                [](const ui::SettingsRow& row) {
                                    return row.id.starts_with("wii.");
                                }),
           "no Wii Remote, no line for one");
    rig.wiiRemotes = device::WiiRemotes{.dolphinBars = 1, .barSlots = {}};
    rig.later();
    expect(rig.row("wii.bar").label == "DolphinBar (Wii Remote mode)" &&
               rig.row("wii.bar").note == "Wii games play the remotes synced to it",
           "a DolphinBar in Wii Remote mode is named");
    rig.wiiRemotes.barsReachable = false;
    rig.later();
    expect(rig.row("wii.bar").note.find("udev") != std::string::npos,
           "one Dolphin cannot open says what it needs");
    rig.wiiRemotes = device::WiiRemotes{.otherModeBars = 1, .bluetoothRemotes = 2, .barSlots = {}};
    rig.later();
    expect(rig.row("wii.bar.mode").note.find("mode 4") != std::string::npos,
           "a DolphinBar in another mode is told to switch to mode 4");
    expect(rig.row("wii.bluetooth").label == "2 Wii Remotes", "Bluetooth remotes are counted");
}

/// Writes one line to a fake sysfs file.
void put(const std::filesystem::path& file, const std::string& text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream{file} << text << "\n";
}

std::string lineOf(const std::filesystem::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

/// An Xbox wireless adapter `id` bound to xone, or to no driver; its interface folder.
std::filesystem::path xboxDongle(const device::UsbPlaces& usb, const std::string& id, bool driver) {
    put(usb.devices / id / "idVendor", "045e");
    put(usb.devices / id / "idProduct", "02fe");
    put(usb.devices / id / "power" / "runtime_status", "active");
    const std::filesystem::path interface = usb.devices / (id + ":1.0");
    std::filesystem::create_directories(interface);
    if (driver) {
        std::filesystem::create_symlink("../../../bus/usb/drivers/xone-dongle",
                                        interface / "driver");
        put(interface / "pairing", "0");
    }
    return interface;
}

void xboxAdapterPairsAndDisconnects() {
    Rig rig;
    rig.openOn("controllers");
    expect(std::ranges::none_of(rig.controller.tabs()[1].rows,
                                [](const ui::SettingsRow& row) {
                                    return row.id.starts_with("xbox.");
                                }),
           "no Xbox adapter, no line for one");
    const std::filesystem::path interface = xboxDongle(rig.usb, "1-4", true);
    rig.later();
    expect(rig.row("xbox.pair:1-4").label == "Xbox wireless adapter" &&
               rig.row("xbox.pair:1-4").note == "No controller connected" &&
               rig.row("xbox.pair:1-4").value == "Start pairing",
           "the adapter is listed with Start pairing");
    rig.press(Action::Right);
    rig.on("xbox.pair:1-4", Action::Accept);
    expect(lineOf(interface / "pairing") == "1", "Start pairing tells the driver to pair");
    expect(rig.row("xbox.pair:1-4").value == "Stop pairing" &&
               rig.row("xbox.pair:1-4").note.starts_with("Pairing"),
           "and the row shows it pairing");
    put(interface / "gip0" / "gip0.0" / "input" / "input30" / "name", "Microsoft Xbox Controller");
    put(interface / "pairing", "0");
    rig.later();
    expect(rig.row("xbox.pair:1-4").note == "1 controller connected" && !rig.said.empty() &&
               rig.said.back() == "Paired Microsoft Xbox Controller",
           "a controller joining ends pairing, and is said");
    expect(rig.row("xbox.off:1-4/gip0").label == "Microsoft Xbox Controller" &&
               rig.row("xbox.off:1-4/gip0").value == "Disconnect",
           "the controller is listed under its adapter");
    rig.on("xbox.off:1-4/gip0", Action::Accept);
    expect(lineOf(interface / "gip0" / "power_off") == "1", "Disconnect turns it off");
    rig.on("xbox.pair:1-4", Action::Accept);
    rig.on("xbox.pair:1-4", Action::Accept);
    expect(rig.row("xbox.pair:1-4").value == "Start pairing" &&
               lineOf(interface / "pairing") == "0" &&
               rig.said.back() == "Pairing: hold the pair button on the controller",
           "Stop pairing stops it without saying it ended");
    rig.on("xbox.pair:1-4", Action::Accept);
    expect(rig.row("xbox.pair:1-4").value == "Stop pairing" &&
               rig.said.back() == "Pairing: hold the pair button on the controller",
           "starting it says what to do on the controller");
    put(interface / "pairing", "0");
    rig.later();
    expect(rig.row("xbox.pair:1-4").value == "Start pairing" &&
               rig.said.back() == "Pairing ended: no controller joined",
           "pairing that times out says no controller joined");
}

void aDeadXboxAdapterSaysItIsNotWorking() {
    Rig rig;
    rig.openOn("controllers");
    xboxDongle(rig.usb, "1-5", false);
    xboxDongle(rig.usb, "1-6", true);
    put(rig.usb.devices / "1-6" / "power" / "runtime_status", "suspended");
    rig.later();
    expect(rig.row("xbox.pair:1-5").value == "Not working" &&
               rig.row("xbox.pair:1-5").note.find("xone") != std::string::npos,
           "an adapter with no driver is not working");
    expect(rig.row("xbox.pair:1-6").value == "Not working" &&
               rig.row("xbox.pair:1-6").note.find("unplug") != std::string::npos,
           "one that stopped answering is not working, and says to replug it");
}

void anAdapterThatNeverConnectsSaysToReplugIt() {
    Rig rig;
    rig.openOn("controllers");
    put(rig.usb.devices / "3-0:1.0" / "usb3-port2" / "state", "default");
    rig.later();
    expect(std::ranges::none_of(rig.controller.tabs()[1].rows,
                                [](const ui::SettingsRow& row) {
                                    return row.id.starts_with("xbox.");
                                }),
           "without xone loaded, a port stuck connecting is no adapter");
    std::filesystem::create_directories(rig.usb.drivers / "xone-dongle");
    rig.later();
    expect(rig.row("xbox.pair:3-2").value == "Not responding" &&
               rig.row("xbox.pair:3-2").note.find("port 3-2") != std::string::npos &&
               rig.row("xbox.pair:3-2").note.find("unplug") != std::string::npos,
           "with xone loaded and no adapter, the stuck port says to replug it");
}

/// What changes away from the screen shows on it, with nobody telling it by hand.
void changesFromOutsideShow() {
    Rig rig;
    rig.openOn("audio");
    expect(rig.row("sink:1").value == "In use", "the first output plays");
    expect(rig.outputs.choose("2").empty() && rig.row("sink:2").value == "In use",
           "an output picked elsewhere shows");
    rig.settle();
    expect(rig.bluetooth.setPowered(false).empty(), "Bluetooth is turned off elsewhere");
    expect(rig.row("bluetooth.busy").label == "Turning Bluetooth off", "its tab says so at once");
    rig.settle();
    expect(!rig.row("bluetooth.power").on, "and shows it off");
}

void audioChoosesTheOutput() {
    Rig rig;
    rig.openOn("audio");
    rig.on("sink:2", Action::Accept);
    expect(rig.row("sink:2").value == "In use" && rig.row("sink:1").value == "Use",
           "choosing makes the output the one in use");
}

void audioChoosesTheShownScreensSink() {
    Rig rig;
    rig.shownScreen = display::DrmScreen{
        .connector = "DP-2", .monitorName = "Monitor", .identity = "DEL:A0F1:1", .gpu = ""};
    rig.openOn("audio");
    while (!rig.screenSound.reading()) {
        rig.screenSound.poll(std::chrono::steady_clock::now(), true);
    }
    expect(rig.row("audio.screen").note ==
               "Monitor (DP-2) has no sound output, so sound plays on the system default",
           "the tab says what the shown screen plays on");
    expect(rig.row("audio.follow").value == "On" && rig.row("screenSink:speakers").value == "Use",
           "it follows the screen at first");
    rig.on("screenSink:speakers", Action::Accept);
    expect(rig.row("screenSink:speakers").value == "In use" &&
               rig.row("audio.follow").value == "Use" &&
               rig.row("audio.screen").note == "Monitor (DP-2) plays on Speakers",
           "a sink picked for the screen plays there");
    rig.on("audio.follow", Action::Accept);
    expect(rig.row("audio.follow").value == "On" && rig.row("screenSink:speakers").value == "Use",
           "Follow the screen gives the choice up");
}

void displayShowsTheOutput() {
    Rig rig;
    rig.openOn("display");
    expect(rig.row("output").value == "1920 x 1080 at 60 Hz", "the output line");
    expect(rig.row("screen:eDP-1").value == "In use" && rig.row("screen:DP-2").value == "Use" &&
               rig.row("screen:DP-2").label == "DisplayPort (DP-2)",
           "each screen, the one " OPENSU_DISPLAY_NAME " is on in use");
    rig.press(Action::Right);
    rig.on("screen:DP-2", Action::Accept);
    expect(rig.row("screen:DP-2").value == "In use" && rig.row("screen:eDP-1").value == "Use",
           "Use moves " OPENSU_DISPLAY_NAME " to that screen");
}

void pairedDevicesOfferTheirGames() {
    Rig rig;
    rig.paired = {{.id = "f", .name = "Fedora", .inReach = true, .installs = true, .games = 1000},
                  {.id = "a", .name = "Ally", .inReach = true, .installs = false, .games = {}},
                  {.id = "t", .name = "Tablet", .inReach = false, .installs = false, .games = {}}};
    rig.controller.openAt(app::DevicesController::pairedTabId, {});
    rig.ui.frame(1.0);
    expect(rig.controller.tab() == "Paired devices", "paired devices have a tab");
    expect(rig.row("paired.install:f").value == "1000 to install" &&
               rig.row("paired.install:a").value == "Not allowed" &&
               rig.row("paired.install:t").value == "Away",
           "each says how many games it could install, or why it takes none");
    rig.on("paired.install:f", Action::Accept);
    expect(rig.calls == std::vector<std::string>{"install games on f"},
           "Install games opens that device's list");
}

void backGoesToTheTabsThenCloses() {
    Rig rig;
    rig.openOn("audio");
    rig.press(Action::Right);
    expect(!rig.ui.navigator.focused().starts_with("tabs/"), "Right reaches the rows");
    rig.press(Action::Back);
    expect(rig.controller.isOpen() && rig.ui.navigator.focused() == "tabs/audio",
           "Back leaves the rows for the tab");
    rig.press(Action::Back);
    expect(!rig.controller.isOpen(), "Back again closes the screen");
}

} // namespace

void aCheckLogsEveryReading() {
    const std::filesystem::path dir =
        std::filesystem::path{OPENSU_TEST_SCRATCH} / "devices_controller" / "log";
    std::filesystem::remove_all(dir);
    {
        gamepad::CalibrationLog log{dir, "Elite 2/pad"};
        gamepad::PadAxes axes;
        axes.sticks.leftX = 32767;
        axes.raw.value = {31000, -200, 0, 5, 6, 180};
        log.write("sticks", axes);
        gamepad::PadCalibration saved;
        saved.axes[0] = {-31000, -200, 31000};
        saved.gates[0] = gamepad::StickGate(gamepad::gateDirections, 0.95f);
        log.saved(saved);
    }
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator{dir}) {
        files.push_back(entry.path());
    }
    expect(files.size() == 1 && files[0].filename().string().starts_with("Elite-2-pad-"),
           "a check starts one log named for its pad");
    std::ifstream in{files[0]};
    const std::string text{std::istreambuf_iterator<char>{in}, {}};
    expect(text.find("sticks,31000,-200,5,6,0,180,32767,") != std::string::npos,
           "each reading has its step, the raw axes and what games get");
    expect(text.find("# saved axis0=-31000,-200,31000") != std::string::npos &&
               text.find("gate0=0.950;") != std::string::npos,
           "and the calibration saved");
}

int main() try {
    wifiListsTheNetworksConnectedFirst();
    wifiAsksTheSecuredPassword();
    wifiForgettingAsksFirst();
    wifiSwitchAndQuickSettingsRows();
    aCheckLogsEveryReading();
    hasFourTabs();
    opensAtARowOfAnotherTab();
    joyConsSplitAndJoin();
    withoutBluetoothItsTabIsLeftOut();
    bluetoothActionsGoThroughTheSession();
    bluetoothScansWhileItsTabShows();
    aScanThatCannotStartSaysWhyOnItsRow();
    forgettingAsksFirst();
    aRefusalIsSaid();
    controllersShowTheLiveButtonTest();
    padRowsAreTheControllersTabs();
    theBluetoothSwitchStandsAlone();
    aPadIsCalibratedFromItsRow();
    wiiRemotesSayWhatWiiGamesPlay();
    xboxAdapterPairsAndDisconnects();
    aDeadXboxAdapterSaysItIsNotWorking();
    anAdapterThatNeverConnectsSaysToReplugIt();
    changesFromOutsideShow();
    audioChoosesTheOutput();
    audioChoosesTheShownScreensSink();
    displayShowsTheOutput();
    pairedDevicesOfferTheirGames();
    backGoesToTheTabsThenCloses();
    std::printf("devices_controller: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
