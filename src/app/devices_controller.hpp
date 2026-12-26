// devices_controller — what the Devices screen holds and does. Its tabs: Wi-Fi (on and off, the
// networks in reach with their signal, the connected one first, to join, leave or forget, asking a
// new secured network's password on the on-screen keyboard; shown only where NetworkManager runs
// the Wi-Fi), Bluetooth (the adapter,
// scanning while the tab shows with a way to restart it, shown only where the machine has a
// Bluetooth service; and each device to pair, connect, disconnect or forget), Controllers (the
// connected pads with player order, battery and a live button test, the stick lights where the
// handheld has them, a DolphinBar's mode and Bluetooth Wii Remotes, each Xbox wireless adapter with
// Start pairing and its controllers' Disconnect, and the way to the shortcut remapping), Audio
// output (where the shown screen's sound plays: following the screen or a sink chosen for it, or,
// with no screen known, the default output), Display (the output's size) and, while LAN is on with
// devices paired, Paired devices (each one's Install games). Volume, brightness and the interface
// size are `SystemControls`'. Everything it changes goes through the owner of that thing:
// `WifiSession`, `BluetoothSession`, `ScreenSound` and `AudioDevices`.
#pragma once

#include <chrono>
#include <functional>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "audio_devices.hpp"
#include "bluetooth_session.hpp"
#include "controller_roster.hpp"
#include "device/wii_remotes.hpp"
#include "device/xbox_dongles.hpp"
#include "device_tabs.hpp"
#include "gamepad/forward_map.hpp"
#include "gyro_calibration.hpp"
#include "host/screens.hpp"
#include "keyboard_pad.hpp"
#include "observe/follows.hpp"
#include "observe/observable.hpp"
#include "pad_calibration_flow.hpp"
#include "ring_light_settings.hpp"
#include "screen_sound.hpp"
#include "system_controls.hpp"
#include "ui/row_widgets.hpp"
#include "ui/screen_stack.hpp"
#include "ui/setting_row.hpp"
#include "wifi_session.hpp"

namespace opensu::app {

class DevicesController final : public ui::RowActions {
  public:
    using Clock = std::chrono::steady_clock;

    /// How often the controllers' batteries are looked at while the tab shows.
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

    /// What the screen asks of the shell app.
    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Opens the Settings screen on its category `category`.
        std::function<void(const std::string& category)> openSettings;
        /// The output's size and refresh rate as a line ("2560 x 1440 at 60 Hz").
        std::function<std::string()> output;
        /// The real Wii Remotes there are now (`device::findWiiRemotes`).
        std::function<device::WiiRemotes()> wiiRemotes;
        /// The Xbox wireless adapters there are now (`device::findXboxDongles`).
        std::function<std::vector<device::XboxDongle>()> xboxDongles;
        /// Opens the screen on its Wi-Fi tab from Quick settings, closing what covers it; the
        /// screen opens it itself without.
        std::function<void()> openWifi;
        /// The devices paired over the LAN; empty, or no hook, leaves their tab out.
        std::function<std::vector<PairedDevice>()> pairedDevices{};
        /// Opens the Install games page of the paired device `id`.
        std::function<void(const std::string& id)> openInstallGames{};
        /// Splits the Joy-Con pair `id`, or joins the half `id` with the other one.
        std::function<void(const std::string& id, bool joined)> joinJoyCons{};
        /// Makes the pad `id` one player number earlier; none where openSU does not order them.
        std::function<void(const std::string& id)> movePadUp{};
    };

    /// What the rows act on.
    struct Services {
        /// Null where the machine has no Bluetooth service; the tab is then left out.
        BluetoothSession* bluetooth;
        ControllerRoster& controllers;
        AudioDevices& outputs;
        /// The shown screen's sound and the sink chosen for it.
        ScreenSound& screenSound;
        /// The stick lights' rows on the Controllers tab.
        RingLightSettings& lights;
        /// Each pad's Calibrate row.
        PadCalibrationFlow& calibration;
        GyroCalibration& gyro;
        /// The screens Display offers; null for none.
        host::Screens* screens;
        /// The pads' back buttons by the names their maker gives them.
        std::span<const gamepad::BackButton> backButtons;
        /// Null where NetworkManager runs no Wi-Fi; the tab is then left out.
        WifiSession* wifi{nullptr};
        /// Asks a network's password; null leaves secured networks to be saved elsewhere.
        KeyboardPad* keyboard{nullptr};
        /// The volume, brightness and interface size, on Audio and Display; null leaves them out.
        SystemControls* system{nullptr};
    };

    /// The screen goes on `navigator`'s stack, under `chrome`.
    DevicesController(gpu2d::ui::Navigator& navigator, const ui::Chrome& chrome, Services services,
                      audio::SdlSoundPlayer& sounds, Hooks hooks)
        : navigator_{navigator}, chrome_{chrome}, bluetooth_{services.bluetooth},
          controllers_{services.controllers}, outputs_{services.outputs},
          screenSound_{services.screenSound}, lights_{services.lights},
          calibration_{services.calibration}, gyro_{services.gyro}, screens_{services.screens},
          backButtons_{services.backButtons}, wifi_{services.wifi}, keyboard_{services.keyboard},
          system_{services.system}, sounds_{sounds}, hooks_{std::move(hooks)} {
    }

    /// Opens the screen on its first tab.
    void open();
    /// Opens the screen on `tab`, focused on `row` when it is not empty.
    void openAt(const std::string& tab, const std::string& row);
    /// Closes the screen and what is over it with iiSU's Close sound; the scan ends with it.
    void close();
    [[nodiscard]] bool isOpen() const;
    /// Shows the rows again whenever `value`, which one of them reads, changes.
    template <typename T> void follow(const observe::Observable<T>& value) {
        follows_.add(value);
    }
    /// The same for a `value` mostly of other things: only when `part`, what the rows read of it,
    /// is another.
    template <typename T, typename Part>
    void follow(const observe::Observable<T>& value, Part part) {
        follows_.add(value, std::move(part));
    }
    /// The focus goes back to the tabs; the trail's "Devices" level does this.
    void showTabs();
    /// Keeps the controllers' batteries fresh while their tab shows. Main loop only.
    void tick(Clock::time_point now);

    /// The chosen tab's name, or empty when the screen is closed.
    [[nodiscard]] std::string tab() const;
    /// Whether the Bluetooth tab shows, which is when BlueZ is read and scanned.
    [[nodiscard]] bool showsBluetooth() const;
    /// Whether the Wi-Fi tab shows, which is when the radio looks for networks.
    [[nodiscard]] bool showsWifi() const;
    /// Whether the machine is on Wi-Fi and its signal as NetworkManager told it; nothing without
    /// NetworkManager's Wi-Fi or before it answers.
    [[nodiscard]] std::optional<device::WifiStatus> wifiStatus() const;
    /// What Settings' Wi-Fi row reads ("Connected to Home"); nothing without NetworkManager's
    /// Wi-Fi.
    [[nodiscard]] std::optional<std::string> wifiSummary() const;

    // What the screen asks.
    /// The tabs' names, as the Guide menu's Devices row lists them ("Wi-Fi, Controllers, Audio").
    [[nodiscard]] std::string contents();
    /// The tabs in their order, as last built.
    [[nodiscard]] const std::vector<ui::SettingsCategory>& tabs();
    /// Each connected pad (its name, player and battery, the buttons it holds), or one row saying
    /// none is; the Controllers tab's and Quick settings' rows.
    [[nodiscard]] std::vector<ui::SettingsRow> padRows() const;
    /// The Bluetooth switch as the Bluetooth tab heads with it, "Checking" until BlueZ answers;
    /// nothing without a Bluetooth service or adapter.
    [[nodiscard]] std::vector<ui::SettingsRow> bluetoothSwitch() const;
    /// Disconnect controller, which disconnects the pad that pressed it; Quick settings' row.
    [[nodiscard]] static ui::SettingsRow disconnectRow();
    /// The Wi-Fi switch and Wi-Fi networks, which opens the Wi-Fi tab; Quick settings' rows.
    /// "Checking" until NetworkManager answers; nothing without its Wi-Fi.
    [[nodiscard]] std::vector<ui::SettingsRow> wifiRows() const;
    /// The tab the screen shows; the screen's tabs set it.
    [[nodiscard]] const std::string& chosen() const noexcept {
        return chosen_;
    }
    void choose(const std::string& tab);
    /// The Paired devices tab's id.
    static constexpr const char* pairedTabId = "paired";
    void run(const std::string& id, int step) override;
    void openPage(const std::string& id) override;
    void setLevel(const std::string& id, int level) override;
    /// X on a paired device: forgets it, asking first.
    void secondary(const std::string& id) override;

    /// Disconnects the pad `source` (`gamepad::PadInfo::id`) the way its row here does: over
    /// Bluetooth, or through its Xbox wireless adapter. Empty when asked, else why not.
    [[nodiscard]] std::string disconnectPad(const std::string& source);
    /// Whether the player chose to disconnect the controller called `name` here; true once, for
    /// the disconnect it brought.
    [[nodiscard]] bool chosen(const std::string& name);

  private:
    /// Has the rows built again for what no owner tells of: the tab chosen, the screens, and what
    /// is read from the system's files.
    void refresh();
    [[nodiscard]] ui::SettingsCategory wifiTab() const;
    [[nodiscard]] ui::SettingsCategory bluetoothTab() const;
    [[nodiscard]] ui::SettingsCategory controllersTab() const;
    [[nodiscard]] ui::SettingsCategory audioTab() const;
    /// The inputs to choose between, and the volume of each device that is not the default output.
    void addInputsAndLevels(std::vector<ui::SettingsRow>& rows) const;
    /// The machine's own `controls` as the rows Settings has them as.
    void addSystem(std::vector<ui::SettingsRow>& rows,
                   std::initializer_list<SystemControl> controls) const;
    [[nodiscard]] ui::SettingsCategory displayTab() const;
    [[nodiscard]] static ui::SettingsCategory pairedTab(const std::vector<PairedDevice>& devices);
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
    /// Reads the Xbox adapters again and says how a pairing that ended went.
    void readDongles();
    /// Reads the screens again.
    void readScreens();
    /// Tells the player why a change was refused.
    void refuse(const std::string& reason);
    /// Disconnects `device` over Bluetooth, noting it as the player's choice; empty, else why not.
    [[nodiscard]] std::string disconnect(const host::BluetoothDevice& device);
    /// Turns `pad` off through its adapter, noting it as the player's choice.
    [[nodiscard]] std::string disconnect(const device::XboxController& pad);

    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    BluetoothSession* bluetooth_;
    ControllerRoster& controllers_;
    AudioDevices& outputs_;
    ScreenSound& screenSound_;
    RingLightSettings& lights_;
    PadCalibrationFlow& calibration_;
    GyroCalibration& gyro_;
    host::Screens* screens_;
    std::span<const gamepad::BackButton> backButtons_;
    WifiSession* wifi_;
    KeyboardPad* keyboard_;
    SystemControls* system_;
    /// The password the entry card edits, and the network it is for; cleared once used.
    std::string password_;
    std::string passwordFor_;
    /// The screens as last read: on opening, on reaching Display and after a switch.
    std::optional<std::vector<host::Screen>> shownScreens_;
    audio::SdlSoundPlayer& sounds_;
    Hooks hooks_;
    std::string chosen_;
    /// The controllers the player disconnected here whose disconnect has not come yet.
    std::vector<std::string> disconnecting_;
    /// The tabs as last built. Stale, they are rebuilt at the next `tabs()`; until then the old
    /// ones name the open tab.
    std::optional<std::vector<ui::SettingsCategory>> tabs_;
    observe::Follows follows_;
    Clock::time_point refreshedAt_{};
    /// The Xbox adapters as last read, when the tabs were built.
    std::vector<device::XboxDongle> dongles_;
};

} // namespace opensu::app
