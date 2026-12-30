// The rows about what is connected, with Settings a plain value: Wi-Fi's networks with the
// connected one first, joining, the password typed with the pad and as text, forgetting asked
// first, the switch and Quick settings' rows, Bluetooth actions through the session with forgetting
// asked first, the controllers' live button test, a DolphinBar's mode and Bluetooth Wii Remotes,
// and the audio output choice (the default output, or a sink for the shown screen).
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "devices_rig.hpp"
#include "gamepad/calibration_log.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using gpu2d::ui::Action;
using test::expect;

/// The devices with a stack of screens for what they ask.
struct Rig : test::DevicesRig {
    struct Stack {
        test::InterfaceRig ui;
        audio::SdlSoundPlayer sounds;
    };

    explicit Rig(bool withBluetooth = true, bool withWifi = false)
        : Rig{std::make_unique<Stack>(), withBluetooth, withWifi} {
    }
    /// Presses `id` on the screen on top.
    void on(const std::string& id) {
        ui.frame(1.0);
        expect(ui.navigator.focus(id), ("a button " + id).c_str());
        press(Action::Accept);
    }
    void press(Action action) {
        stack->ui.navigator.act(action);
        stack->ui.frame(1.0);
    }

    std::unique_ptr<Stack> stack;
    test::InterfaceRig& ui;

  private:
    Rig(std::unique_ptr<Stack> made, bool withBluetooth, bool withWifi)
        : DevicesRig{made->ui.navigator, made->sounds, withBluetooth, withWifi},
          stack{std::move(made)}, ui{stack->ui} {
        ui.frame(1.0);
    }
};

void joyConsSplitAndJoin() {
    Rig rig{true, true};
    const auto rowIds = [&rig] {
        rig.page = "controllers";
        rig.later();
        std::vector<std::string> ids;
        for (const gamepad::PadInfo& pad : rig.pads) {
            for (const ui::SettingsRow& row : rig.padRows(pad.id)) {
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
    rig.pads = {gamepad::PadInfo{
        .id = "l", .name = "Left", .uniq = {}, .calibration = {}, .joyCons = JoyCons::Joined}};
    expect(rowIds() == std::vector<std::string>{"joycons.split:l"}, "a pair can be split");
}

void eachPadHasAPageOfItsOwn() {
    Rig rig;
    rig.show("controllers");
    rig.pads = {{"a", "Xbox Pad", "", "Xbox Pad"}, {"b", "Xbox Pad", "", "Xbox Pad 2"}};
    const auto card = [&rig](const std::string& id) {
        return test::need(rig.row("controller:" + id).pad, "a card");
    };
    expect(card("a").player == 1 && card("b").player == 2,
           "two of one make are told apart by their player number");
    gamepad::Event event;
    event.kind = gamepad::Event::Kind::Button;
    event.button = gamepad::Button::A;
    event.pressed = true;
    event.source = "b";
    rig.roster.note(event);
    expect(!card("b").held.empty() && card("a").held.empty(),
           "the one being pressed shows it in the list");
    rig.controller.run("pads.player:b", 1);
    rig.controller.run("pads.player:a", 1);
    expect(rig.calls == std::vector<std::string>{"b is player 1", "a is player 2"},
           "its page changes its player number");
    rig.calls.clear();
    rig.controller.resetOrForget("controller:b");
    expect(rig.calls == std::vector<std::string>{"b shakes"}, "Identify vibrates that one alone");
    rig.controller.run("pads.colour:b", 3);
    expect(card("b").colour == "red" && card("a").colour.empty(),
           "a colour given to one is not the other's");
    rig.controller.setLevel("pads.vibration:b", 40);
    expect(rig.row("pads.vibration:b").level == 40 && rig.row("pads.vibration:a").level == 100,
           "its vibration is its own");
    expect(rig.calls.back() == "b shakes", "and is felt as it is set");
    rig.controller.setLevel("pads.vibration:b", 0);
    rig.calls.clear();
    rig.controller.run("pads.identify:b", 0);
    expect(rig.calls.empty() && !rig.said.empty(), "one that must not vibrate says so instead");
    rig.pads.pop_back();
    expect(rig.padRows("b").front().label == "Not connected", "its page says when it left");
}

void wifiListsTheNetworksConnectedFirst() {
    Rig rig{true, true};
    rig.show("wifi");
    expect(rig.controller.showsWifi() && rig.radioWifi.log == std::vector<std::string>{"scan"},
           "its page shows, and the radio looks for networks");
    const ui::SettingsRow power = rig.row("wifi.power");
    expect(power.label == "Wi-Fi" && power.note == "Connected to Home · Signal 56%",
           "the switch says where it is connected and how strongly");
    std::vector<std::string> networks;
    for (const ui::SettingsRow& row : rig.rows()) {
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
    expect(test::need(rig.controller.wifiStatus(), "a Wi-Fi status").percent == 56,
           "the status line's signal");

    rig.radioWifi.log.clear();
    rig.controller.run("wifi:Cafe", 0);
    rig.settle();
    expect(rig.radioWifi.log == std::vector<std::string>{"connect Cafe"},
           "an open network joins with no password asked");
    expect(rig.wifi.joining() == "Cafe" && rig.row("wifi.joining").label == "Connecting to Cafe",
           "the join shows while it runs");
}

void wifiAsksTheSecuredPassword() {
    Rig rig{true, true};
    rig.show("wifi");
    rig.radioWifi.log.clear();
    rig.controller.run("wifi:Attic", 0);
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

void wifiForgets() {
    Rig rig{true, true};
    rig.show("wifi");
    rig.radioWifi.log.clear();
    const ui::SettingsRow& home = rig.row("wifi:Home");
    expect(home.secondary == "Forget" && !home.secondaryConfirm.empty(), "X asks first");
    rig.controller.resetOrForget("wifi:Home");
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
    expect(rig.page == "wifi", "which opens the Wi-Fi page");
    rig.controller.run("wifi.power", 0);
    rig.settle();
    expect(rig.radioWifi.log.back() == "off" && rig.row("wifi.power").note == "Off" &&
               !rig.row("wifi.power").secondary.size(),
           "the switch turns Wi-Fi off");
    for (const ui::SettingsRow& row : rig.rows()) {
        expect(!row.id.starts_with("wifi:"), "no networks while Wi-Fi is off");
    }
    Rig without{true, false};
    expect(without.controller.wifiRows().empty() && !without.controller.wifiStatus(),
           "no NetworkManager, no Wi-Fi rows");
}

void pagesFollowTheMachine() {
    Rig rig;
    expect(!rig.controller.rows("wifi") && rig.controller.rows("bluetooth") &&
               rig.controller.rows("controllers") && rig.controller.rows("audio") &&
               rig.controller.rows("display") && !rig.controller.rows("paired"),
           "no Wi-Fi without NetworkManager, no Paired devices with none paired");
    expect(!rig.controller.showsBluetooth(), "closed it reads no radio");
    rig.show("bluetooth");
    expect(rig.controller.showsBluetooth(), "its page showing, it does");
    const Rig without{false};
    expect(!without.controller.rows("bluetooth"), "no Bluetooth without a Bluetooth service");
}

void bluetoothActionsGoThroughTheSession() {
    Rig rig;
    rig.show("bluetooth");
    rig.radio.log.clear();
    expect(rig.row("bt:/d/buds").value == "Pair", "an unpaired device offers Pair");
    rig.controller.run("bt:/d/buds", 0);
    rig.settle();
    expect(rig.radio.log.front() == "pair /d/buds", "A pairs it");
    expect(rig.row("bt:/d/buds").value == "Disconnect", "and it is connected after");
    expect(rig.row("bt:/d/pad").value == "Connect", "a paired device offers Connect");
    rig.controller.run("bluetooth.power", 0);
    rig.settle();
    expect(!test::need(rig.radio.state.adapter, "an adapter").powered,
           "the power row switches the adapter off");
    expect(rig.radio.log.back() == "stop" && !rig.radio.state.scanning,
           "and the scan ends with it");
    expect(rig.rows().size() == 1, "an adapter that is off lists no devices");
}

void bluetoothScansWhileItsPageShows() {
    Rig rig;
    rig.show("bluetooth");
    expect(rig.radio.log == std::vector<std::string>{"scan"}, "opening the page starts a scan");
    expect(rig.row("bluetooth.scan").value == "Scanning",
           "the row says so with the change, before BlueZ is read again");
    rig.controller.run("bluetooth.rescan", 0);
    rig.settle();
    expect(rig.radio.log == std::vector<std::string>{"scan", "stop", "scan"},
           "Restart scanning ends the scan and starts another");
    expect(rig.row("bluetooth.scan").value == "Scanning", "which shows at once");
    rig.show("controllers");
    expect(rig.radio.log.back() == "stop" && !rig.bluetooth.scanning(),
           "leaving the page ends the scan");
    rig.show("bluetooth");
    rig.show({});
    expect(rig.radio.log.back() == "stop" && !rig.bluetooth.scanning(), "so does closing Settings");
}

void aScanThatCannotStartSaysWhyOnItsRow() {
    Rig rig;
    rig.radio.refusal = "scanning needs bluetoothctl (package bluez)";
    rig.show("bluetooth");
    rig.settle();
    expect(rig.radio.log == std::vector<std::string>{"scan"}, "it is tried once, not every frame");
    expect(rig.row("bluetooth.scan").value == "Not scanning" &&
               rig.row("bluetooth.scan").note == rig.radio.refusal,
           "the row carries the reason");
    expect(!rig.bluetooth.takeNotice(), "and no toast does");
}

void forgettingAsksFirst() {
    Rig rig;
    rig.show("bluetooth");
    expect(rig.row("bt:/d/pad").secondary == "Forget" && rig.row("bt:/d/buds").secondary.empty(),
           "only a paired device can be forgotten");
    expect(!rig.row("bt:/d/pad").secondaryConfirm.empty(), "X asks first");
    rig.radio.log.clear();
    rig.controller.resetOrForget("bt:/d/pad");
    rig.settle();
    expect(rig.radio.log == std::vector<std::string>{"remove /d/pad"},
           "confirmed, it is forgotten");
}

void aRefusalIsSaid() {
    Rig rig;
    rig.radio.refusal = "org.bluez.Error.Failed";
    rig.show("bluetooth");
    rig.controller.run("bt:/d/pad", 0);
    rig.settle();
    expect(test::need(rig.bluetooth.takeNotice(), "a notice").error,
           "the session carries the reason to the player");
}

void controllersShowTheLiveButtonTest() {
    Rig rig;
    rig.show("controllers");
    const std::string id = "controller:/dev/input/event5";
    const auto card = [&rig, &id] {
        return test::need(rig.row(id).pad, "a card");
    };
    expect(card().held.empty() && card().battery == device::BatteryStatus{90, false},
           "nothing held, and the battery");
    gamepad::Event event;
    event.kind = gamepad::Event::Kind::Button;
    event.button = gamepad::Button::A;
    event.pressed = true;
    event.source = "/dev/input/event5";
    rig.roster.note(event);
    expect(!card().held.empty(), "the held button shows");
    event.button = gamepad::Button::R4;
    rig.roster.note(event);
    expect(card().held.find("M1") != std::string::npos &&
               card().held.find("R4") == std::string::npos,
           "a back button shows by its maker's name");
}

void padRowsAreControllersRows() {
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
    rig.show("controllers");
    const std::string id = "calibrate:/dev/input/event5";
    expect(rig.row(id).value == "Open" && rig.row(id).secondary.empty() &&
               std::ranges::none_of(rig.rows(),
                                    [](const ui::SettingsRow& row) {
                                        return row.id.starts_with("check:");
                                    }),
           "one row per pad opens the screen, with nothing to reset before a calibration");
    rig.controller.run(id, 0);
    rig.ui.frame(2.0);
    expect(rig.ui.navigator.top() != nullptr && rig.ui.navigator.top()->id() == "pad.check" &&
               !rig.calibration.measuring(),
           "it shows the pad as games get it, measuring nothing");
    rig.on("pad.check.again");
    expect(rig.calibration.measuring(), "Calibrate on it starts measuring");
    rig.calibration.service(app::PadCalibrationFlow::Clock::now());
    expect(!rig.calibration.measuring() && !rig.said.empty() &&
               rig.said.back().find("left before") != std::string::npos,
           "a pad the source no longer reads ends the measuring and says so");

    rig.show("controllers");
    rig.controller.run(id, 0);
    rig.on("pad.check.again");
    rig.calibration.next();
    rig.calibration.next();
    expect(rig.calibration.measuring(), "Next moves through the sticks and triggers steps");
    rig.calibration.next();
    expect(!rig.calibration.measuring() &&
               rig.said.back().find("Nothing was measured") != std::string::npos,
           "Done after the third step ends it, and with nothing swept says so");

    rig.show("controllers");
    rig.controller.run(id, 0);
    rig.ui.frame(2.0);
    const gpu2d::ui::Screen* shown = rig.ui.navigator.top();
    expect(shown != nullptr && shown->id() == "pad.check", "the screen is up again");
    rig.ui.navigator.closeFrom(*shown);
    rig.ui.frame(2.0);
    rig.calibration.service(app::PadCalibrationFlow::Clock::now());
    rig.show("controllers");
    rig.controller.run(id, 0);
    rig.ui.frame(2.0);
    expect(rig.ui.navigator.top() != nullptr && rig.ui.navigator.top()->id() == "pad.check",
           "closed from outside, it opens again");
}

void wiiRemotesSayWhatWiiGamesPlay() {
    Rig rig;
    rig.show("controllers");
    expect(std::ranges::none_of(rig.rows(),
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
    rig.show("controllers");
    expect(std::ranges::none_of(rig.rows(),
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
    rig.controller.run("xbox.pair:1-4", 0);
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
    rig.controller.run("xbox.off:1-4/gip0", 0);
    expect(lineOf(interface / "gip0" / "power_off") == "1", "Disconnect turns it off");
    rig.controller.run("xbox.pair:1-4", 0);
    rig.controller.run("xbox.pair:1-4", 0);
    expect(rig.row("xbox.pair:1-4").value == "Start pairing" &&
               lineOf(interface / "pairing") == "0" &&
               rig.said.back() == "Pairing: hold the pair button on the controller",
           "Stop pairing stops it without saying it ended");
    rig.controller.run("xbox.pair:1-4", 0);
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
    rig.show("controllers");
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
    rig.show("controllers");
    put(rig.usb.devices / "3-0:1.0" / "usb3-port2" / "state", "default");
    rig.later();
    expect(std::ranges::none_of(rig.rows(),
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
    rig.show("audio");
    expect(rig.row("sink:1").value == "In use", "the first output plays");
    expect(rig.outputs.choose("2").empty() && rig.row("sink:2").value == "In use",
           "an output picked elsewhere shows");
    rig.show("bluetooth");
    expect(rig.bluetooth.setPowered(false).empty(), "Bluetooth is turned off elsewhere");
    expect(rig.row("bluetooth.busy").label == "Turning Bluetooth off", "its page says so at once");
    rig.settle();
    expect(!rig.row("bluetooth.power").on, "and shows it off");
}

void audioChoosesTheOutput() {
    Rig rig;
    rig.show("audio");
    rig.controller.run("sink:2", 0);
    expect(rig.row("sink:2").value == "In use" && rig.row("sink:1").value == "Use",
           "choosing makes the output the one in use");
}

void audioChoosesTheShownScreensSink() {
    Rig rig;
    rig.shownScreen = display::DrmScreen{
        .connector = "DP-2", .monitorName = "Monitor", .identity = "DEL:A0F1:1", .gpu = ""};
    rig.show("audio");
    while (!rig.screenSound.reading()) {
        rig.screenSound.poll(std::chrono::steady_clock::now(), true);
    }
    expect(rig.row("audio.screen").note ==
               "Monitor (DP-2) has no sound output, so sound plays on the system default",
           "the tab says what the shown screen plays on");
    expect(rig.row("audio.follow").value == "On" && rig.row("screenSink:speakers").value == "Use",
           "it follows the screen at first");
    rig.controller.run("screenSink:speakers", 0);
    expect(rig.row("screenSink:speakers").value == "In use" &&
               rig.row("audio.follow").value == "Use" &&
               rig.row("audio.screen").note == "Monitor (DP-2) plays on Speakers",
           "a sink picked for the screen plays there");
    rig.controller.run("audio.follow", 0);
    expect(rig.row("audio.follow").value == "On" && rig.row("screenSink:speakers").value == "Use",
           "Follow the screen gives the choice up");
}

void displayShowsTheOutput() {
    Rig rig;
    rig.show("display");
    expect(rig.row("output").value == "1920 x 1080 at 60 Hz", "the output line");
    expect(rig.row("screen:eDP-1").value == "In use" && rig.row("screen:DP-2").value == "Use" &&
               rig.row("screen:DP-2").label == "DisplayPort (DP-2)",
           "each screen, the one " OPENSU_DISPLAY_NAME " is on in use");
    rig.controller.run("screen:DP-2", 0);
    expect(rig.row("screen:DP-2").value == "In use" && rig.row("screen:eDP-1").value == "Use",
           "Use moves " OPENSU_DISPLAY_NAME " to that screen");
}

void pairedDevicesOfferTheirGames() {
    Rig rig;
    rig.paired = {{.id = "f", .name = "Fedora", .inReach = true, .installs = true, .games = 1000},
                  {.id = "a", .name = "Ally", .inReach = true, .installs = false, .games = {}},
                  {.id = "t", .name = "Tablet", .inReach = false, .installs = false, .games = {}}};
    rig.show("paired");
    expect(rig.row("paired.install:f").value == "1000 to install" &&
               rig.row("paired.install:a").value == "Not allowed" &&
               rig.row("paired.install:t").value == "Away",
           "each says how many games it could install, or why it takes none");
    rig.controller.openPage("paired.install:f");
    expect(rig.calls == std::vector<std::string>{"install games on f"},
           "Install games opens that device's list");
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
    wifiForgets();
    wifiSwitchAndQuickSettingsRows();
    aCheckLogsEveryReading();
    pagesFollowTheMachine();
    joyConsSplitAndJoin();
    eachPadHasAPageOfItsOwn();
    bluetoothActionsGoThroughTheSession();
    bluetoothScansWhileItsPageShows();
    aScanThatCannotStartSaysWhyOnItsRow();
    forgettingAsksFirst();
    aRefusalIsSaid();
    controllersShowTheLiveButtonTest();
    padRowsAreControllersRows();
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
    std::printf("devices_controller: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
