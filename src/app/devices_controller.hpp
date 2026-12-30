// devices_controller — the rows of Settings' pages about what is connected, and what they do. Wi-Fi
// (on and off, the networks in reach with their signal, the connected one first, to join, leave or
// forget, asking a new secured network's password on the on-screen keyboard; only where
// NetworkManager runs the Wi-Fi), Bluetooth (the adapter, scanning while the page shows with a way
// to restart it, only where the machine has a Bluetooth service; and each device to pair, connect,
// disconnect or forget), Controllers (the connected pads with player order, battery and a live
// button test, a DolphinBar's mode and Bluetooth Wii Remotes, each Xbox wireless adapter with Start
// pairing and its controllers' Disconnect), Audio (where the shown screen's sound plays: following
// the screen or a sink chosen for it, or, with no screen known, the default output), Display (the
// output's size, the screens) and, while LAN is on with devices paired, Paired devices (each one's
// Install games). `SettingsController` puts the rest of each page beside them. Everything it
// changes goes through the owner of that thing: `WifiSession`, `BluetoothSession`, `ScreenSound`
// and `AudioDevices`.
#pragma once

#include <chrono>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "audio_devices.hpp"
#include "bluetooth_session.hpp"
#include "controller_roster.hpp"
#include "device/wii_remotes.hpp"
#include "device/xbox_dongles.hpp"
#include "device_pages.hpp"
#include "gamepad/forward_map.hpp"
#include "gyro_calibration.hpp"
#include "host/root_helper.hpp"
#include "host/screens.hpp"
#include "keyboard_pad.hpp"
#include "pad_calibration_flow.hpp"
#include "screen_resolution.hpp"
#include "screen_sound.hpp"
#include "tv_controls.hpp"
#include "ui/row_widgets.hpp"
#include "ui/screen_stack.hpp"
#include "ui/setting_row.hpp"
#include "wifi_session.hpp"

namespace opensu::app {

class DevicesController final : public ui::RowActions {
  public:
    using Clock = std::chrono::steady_clock;

    /// How often the adapters are looked at while Controllers shows.
    static constexpr std::chrono::seconds controllerRefresh{2};

    /// A device paired over the LAN.
    struct PairedDevice {
        std::string id;
        std::string name;
        bool inReach{false};
        /// Whether it lets this one install games there.
        bool installs{false};
        /// How many it could install; nothing until it answered.
        std::optional<std::size_t> games;

        bool operator==(const PairedDevice&) const = default;
    };

    /// What the player sets for one pad, where openSU orders the pads and carries their rumble.
    struct PadChoices {
        /// Makes the pad `id` player `player`, from 1.
        std::function<void(const std::string& id, std::size_t player)> setPlayer;
        /// How strongly the pads of `key` (`ControllerStatus::calibration`) vibrate, in percent.
        std::function<int(const std::string& key)> vibration;
        std::function<void(const std::string& key, int percent)> setVibration;
        /// The colour given to the pads of `key` (`ui::PadColour::key`), empty for none.
        std::function<std::string(const std::string& key)> colour;
        std::function<void(const std::string& key, const std::string& colour)> setColour;
        /// Vibrates the pad `id` for a moment.
        std::function<void(const std::string& id)> shake;
    };

    /// What the screen asks of the shell app.
    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// The output's size and refresh rate as a line ("2560 x 1440 at 60 Hz").
        std::function<std::string()> output;
        /// The real Wii Remotes there are now (`device::findWiiRemotes`).
        std::function<device::WiiRemotes()> wiiRemotes;
        /// The Xbox wireless adapters there are now (`device::findXboxDongles`).
        std::function<std::vector<device::XboxDongle>()> xboxDongles;
        /// Opens Settings on Wi-Fi, from Quick settings, closing what covers it.
        std::function<void()> openWifi;
        /// The devices paired over the LAN; empty, or no hook, leaves their page out.
        std::function<std::vector<PairedDevice>()> pairedDevices{};
        /// Opens the Install games page of the paired device `id`.
        std::function<void(const std::string& id)> openInstallGames{};
        /// Splits the Joy-Con pair `id`, or joins the half `id` with the other one.
        std::function<void(const std::string& id, bool joined)> joinJoyCons{};
        /// The category Settings shows, empty while it is closed.
        std::function<std::string()> shown;
        /// The rows of `page` changed for a reason no owner tells of.
        std::function<void(const std::string& page)> changed;
        std::optional<PadChoices> padChoices{};
        /// Asks to install the root helper, with which Wi-Fi keeps to its channel in remote play.
        std::function<void()> installRootHelper{};
    };

    /// What the rows act on.
    struct Services {
        /// Null where the machine has no Bluetooth service; its page is then left out.
        BluetoothSession* bluetooth;
        ControllerRoster& controllers;
        AudioDevices& outputs;
        /// The shown screen's sound and the sink chosen for it.
        ScreenSound& screenSound;
        /// Each pad's Calibrate row.
        PadCalibrationFlow& calibration;
        GyroCalibration& gyro;
        /// The screens Display offers; null for none.
        host::Screens* screens;
        /// The pads' back buttons by the names their maker gives them.
        std::span<const gamepad::BackButton> backButtons;
        /// Null where NetworkManager runs no Wi-Fi; its page is then left out.
        WifiSession* wifi{nullptr};
        /// Asks a network's password; null leaves secured networks to be saved elsewhere.
        KeyboardPad* keyboard{nullptr};
        /// Whether remote play can hold Wi-Fi's scans; null where it cannot be installed.
        const host::RootHelper* rootHelper{nullptr};
        /// The shown screen's resolution; null leaves its row out.
        ScreenResolution* resolution{nullptr};
        /// The TV on the network; null leaves its rows out.
        TvControls* tv{nullptr};
    };

    /// Questions and the password card go on `navigator`'s stack.
    DevicesController(gpu2d::ui::Navigator& navigator, Services services,
                      audio::SdlSoundPlayer& sounds, Hooks hooks)
        : navigator_{navigator}, bluetooth_{services.bluetooth}, controllers_{services.controllers},
          outputs_{services.outputs}, screenSound_{services.screenSound},
          calibration_{services.calibration}, gyro_{services.gyro}, screens_{services.screens},
          backButtons_{services.backButtons}, wifi_{services.wifi}, keyboard_{services.keyboard},
          rootHelper_{services.rootHelper}, resolution_{services.resolution}, tv_{services.tv},
          sounds_{sounds}, hooks_{std::move(hooks)} {
    }

    /// Follows the page Settings shows, and keeps what is read from the system's files fresh while
    /// Controllers does. Main loop only.
    void tick(Clock::time_point now);
    /// Reads what is slow to read (the outputs, the screens, the Xbox adapters, the Wii Remotes),
    /// as Settings opens.
    void read();

    /// Whether Bluetooth shows, which is when BlueZ is read and scanned.
    [[nodiscard]] bool showsBluetooth() const;
    /// Whether Wi-Fi shows, which is when the radio looks for networks.
    [[nodiscard]] bool showsWifi() const;
    /// Whether the machine is on Wi-Fi and its signal as NetworkManager told it; nothing without
    /// NetworkManager's Wi-Fi or before it answers.
    [[nodiscard]] std::optional<device::WifiStatus> wifiStatus() const;

    /// Whether the row `id` is one of the pages'.
    [[nodiscard]] static bool owns(const std::string& id);
    /// The rows of Settings' page `page` (`device_pages.hpp`) about what is connected; nothing when
    /// this machine has none of it.
    [[nodiscard]] std::optional<std::vector<ui::SettingsRow>> rows(std::string_view page) const;
    /// Whether `id` is the page of one pad.
    [[nodiscard]] static bool isPadPage(std::string_view id);
    /// The page `id` of one pad: its player number, colour, vibration, calibration and
    /// Disconnect, after its card.
    [[nodiscard]] ui::SettingsCategory padPage(const std::string& id) const;
    /// Each connected pad (its name, player and battery, the buttons it holds), or one row saying
    /// none is; Quick settings' rows.
    [[nodiscard]] std::vector<ui::SettingsRow> padRows() const;
    /// The Bluetooth switch as the Bluetooth page heads with it, "Checking" until BlueZ answers;
    /// nothing without a Bluetooth service or adapter.
    [[nodiscard]] std::vector<ui::SettingsRow> bluetoothSwitch() const;
    /// Disconnect controller, which disconnects the pad that pressed it; Quick settings' row.
    [[nodiscard]] static ui::SettingsRow disconnectRow();
    /// The Wi-Fi switch and Wi-Fi networks, which opens the Wi-Fi page; Quick settings' rows.
    /// "Checking" until NetworkManager answers; nothing without its Wi-Fi.
    [[nodiscard]] std::vector<ui::SettingsRow> wifiRows() const;
    void run(const std::string& id, int step) override;
    void openPage(const std::string& id) override;
    void setLevel(const std::string& id, int level) override;
    /// The second action of row `id`, already asked about.
    void resetOrForget(const std::string& id);

    /// Disconnects the pad `source` (`gamepad::PadInfo::id`) the way its row here does: over
    /// Bluetooth, or through its Xbox wireless adapter. Empty when asked, else why not.
    [[nodiscard]] std::string disconnectPad(const std::string& source);
    /// Whether the player chose to disconnect the controller called `name` here; true once, for
    /// the disconnect it brought.
    [[nodiscard]] bool chosen(const std::string& name);

  private:
    /// Whether Settings shows `page`.
    [[nodiscard]] bool shows(std::string_view page) const {
        return shown_ == page;
    }
    [[nodiscard]] std::vector<ui::SettingsRow> wifiPage() const;
    [[nodiscard]] std::vector<ui::SettingsRow> bluetoothPage() const;
    [[nodiscard]] std::vector<ui::SettingsRow> controllersPage() const;
    /// How `pad` is connected, as its row says it.
    [[nodiscard]] std::string linkOf(const ControllerStatus& pad) const;
    /// The Bluetooth device or the Xbox adapter's controller `pad` is; both null for another.
    struct Wireless {
        const host::BluetoothDevice* bluetooth{nullptr};
        const device::XboxController* xbox{nullptr};
    };
    [[nodiscard]] Wireless wirelessOf(const ControllerStatus& pad,
                                      std::span<const device::XboxDongle> dongles) const;
    void setPlayer(const std::string& id, int step);
    void setColour(const std::string& id, int step);
    /// Vibrates the pad `id`, so that it is found in the hand.
    void identify(const std::string& id);
    /// The row shown as `pad`'s card.
    [[nodiscard]] ui::SettingsRow cardOf(const ControllerStatus& pad, std::string id,
                                         ui::RowKind kind) const;
    [[nodiscard]] std::vector<ui::SettingsRow> audioPage() const;
    /// The inputs to choose between, and the volume of each device that is not the default output.
    void addInputsAndLevels(std::vector<ui::SettingsRow>& rows) const;
    [[nodiscard]] std::vector<ui::SettingsRow> displayPage() const;
    [[nodiscard]] static std::vector<ui::SettingsRow>
    pairedPage(const std::vector<PairedDevice>& devices);
    /// The device whose row is `id`, or null.
    [[nodiscard]] const host::BluetoothDevice* deviceOf(const std::string& id) const;
    void runBluetooth(const std::string& id);
    void runWifi(const std::string& id);
    /// The network whose row is `id`, or null.
    [[nodiscard]] const host::WifiNetwork* networkOf(const std::string& id) const;
    /// The entry card asking `network`'s password; joining it once the password is given.
    void askPassword(const host::WifiNetwork& network);
    void closePassword();
    void runXbox(const std::string& id);
    /// Reads the Xbox adapters and the Wii Remotes again and says how a pairing that ended went.
    void readPlugged();
    /// Reads the screens again.
    void readScreens();
    /// Tells the player why a change was refused.
    void refuse(const std::string& reason);
    /// Disconnects `device` over Bluetooth, noting it as the player's choice; empty, else why not.
    [[nodiscard]] std::string disconnect(const host::BluetoothDevice& device);
    /// Turns `pad` off through its adapter, noting it as the player's choice.
    [[nodiscard]] std::string disconnect(const device::XboxController& pad);

    gpu2d::ui::Navigator& navigator_;
    BluetoothSession* bluetooth_;
    ControllerRoster& controllers_;
    AudioDevices& outputs_;
    ScreenSound& screenSound_;
    PadCalibrationFlow& calibration_;
    GyroCalibration& gyro_;
    host::Screens* screens_;
    std::span<const gamepad::BackButton> backButtons_;
    WifiSession* wifi_;
    KeyboardPad* keyboard_;
    const host::RootHelper* rootHelper_;
    ScreenResolution* resolution_;
    TvControls* tv_;
    /// The password the entry card edits, and the network it is for; cleared once used.
    std::string password_;
    std::string passwordFor_;
    /// The screens as last read: as Settings opens, on reaching Display and after a switch.
    std::optional<std::vector<host::Screen>> shownScreens_;
    audio::SdlSoundPlayer& sounds_;
    Hooks hooks_;
    /// The page Settings shows, as `tick` last saw it.
    std::string shown_;
    /// The controllers the player disconnected here whose disconnect has not come yet.
    std::vector<std::string> disconnecting_;
    Clock::time_point pluggedReadAt_{};
    /// The Xbox adapters and the Wii Remotes as last read.
    std::vector<device::XboxDongle> dongles_;
    device::WiiRemotes wiiRemotes_;
};

} // namespace opensu::app
