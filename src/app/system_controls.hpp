// system_controls — the machine's own controls as Settings rows: the volume and mute through
// `VolumeControl`, the brightness through `BrightnessControl`, the power profile through
// `host::PowerProfiles` with the limits in force and what the machine runs at now
// (`host::PerformanceSensors`), the interface size, night light, the screen's turn and keeping
// the machine awake through `Preferences`, the stick lights through `RingLightSettings`. Settings
// shows each on its page; a control the machine cannot change is not offered.
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "brightness_control.hpp"
#include "host/performance_sensors.hpp"
#include "host/power_profiles.hpp"
#include "observe/observable.hpp"
#include "preferences.hpp"
#include "ring_light_settings.hpp"
#include "ui/row_widgets.hpp"
#include "ui/setting_row.hpp"
#include "volume_control.hpp"

namespace opensu::app {

enum class SystemControl : std::uint8_t {
    Volume,
    Mute,
    Brightness,
    PowerProfile,
    /// Whether the machine may sleep by itself.
    KeepAwake,
    /// When the untouched screen turns off by itself.
    ScreenOffAfter,
    /// What the machine runs at now and the power limits in force, as Info rows.
    Readings,
    InterfaceSize,
    NightLight,
    /// Landscape or portrait, where the screen can turn.
    Screen,
    StickLights,
};

class SystemControls final : public ui::RowActions {
  public:
    struct Services {
        VolumeControl& volume;
        BrightnessControl& brightness;
        /// Null without PowerStation or the armoury limits; no power profile is offered.
        host::PowerProfiles* powerProfiles;
        /// Null without the sensors; no readings are offered.
        const host::PerformanceSensors* sensors;
        Preferences& preferences;
        RingLightSettings& lights;
        /// The platform can warm the screen (`nightLightSupported`).
        bool nightLight;
        /// openSU can block the machine's sleep (`host::SleepBlock`).
        bool blocksSleep;
        /// openSU can turn the screen off (`ScreenOff::offered`).
        bool turnsScreenOff;
        /// openSU is the login session, where its own night light shows.
        bool loginSession;
        /// Whether the machine is on its charger; nothing for one without a battery.
        std::function<std::optional<bool>()> onCharger;
    };

    struct Hooks {
        /// Gives the screen the interface size and turn the preferences now hold.
        std::function<void()> applyLayout;
        /// Tells the player why a change was refused.
        std::function<void(const std::string& text)> refused;
        /// Starts installing the root helper, which then sets the power limits itself.
        std::function<void()> allowRootHelper;
    };

    SystemControls(Services services, Hooks hooks);

    /// Reads what is slow to read: the brightness and the power profile. As a panel opens.
    void read();
    /// Every few seconds puts the power profile the player picked back where the firmware dropped
    /// it: after a start, or as the charger goes in or out.
    void poll(std::chrono::steady_clock::time_point now);
    /// Reads the sensors again, for the readings shown while their page is open.
    void readSensors();
    /// The power profile and the sensors' reading as last read, to watch; the volume and the
    /// brightness are their own owners' to watch.
    [[nodiscard]] const observe::Observable<std::optional<host::PowerProfileState>>&
    powerProfile() const noexcept {
        return powerProfile_;
    }
    [[nodiscard]] const observe::Observable<std::optional<host::PerformanceReading>>&
    reading() const noexcept {
        return reading_;
    }
    /// Whether this machine can change `setting` now.
    [[nodiscard]] bool offered(SystemControl setting) const;
    /// `setting`'s rows; none when it is not offered, but Volume says why it is missing.
    [[nodiscard]] std::vector<ui::SettingsRow> rows(SystemControl setting) const;
    /// Whether row `id` is one of these controls'.
    [[nodiscard]] static bool owns(const std::string& id);
    void run(const std::string& id, int step) override;
    void setLevel(const std::string& id, int level) override;

  private:
    void refuse(const std::string& reason) const;
    [[nodiscard]] bool onBattery() const;
    /// The profile the player picked for how the machine is powered now; empty without one.
    [[nodiscard]] const std::string& pickedProfile() const;
    /// Puts the profile `step` away in force and keeps it for how the machine is powered now.
    void stepProfile(int step);
    /// Keeps the profile `step` away for the way the machine is not powered now.
    void stepOtherProfile(int step);
    [[nodiscard]] std::vector<ui::SettingsRow> readingRows() const;

    VolumeControl& volume_;
    BrightnessControl& brightness_;
    host::PowerProfiles* powerProfiles_;
    const host::PerformanceSensors* sensors_;
    Preferences& preferences_;
    RingLightSettings& lights_;
    bool nightLight_;
    bool blocksSleep_;
    bool turnsScreenOff_;
    bool loginSession_;
    std::function<std::optional<bool>()> onCharger_;
    Hooks hooks_;
    observe::Observable<std::optional<host::PowerProfileState>> powerProfile_;
    observe::Observable<std::optional<host::PerformanceReading>> reading_;
    std::chrono::steady_clock::time_point nextKeep_;
    /// How the machine was powered when its profile was last seen to; unset before the first time.
    std::optional<bool> keptOnBattery_;
    /// Keeping the profile was refused; it is not tried again until the player picks one.
    bool keepRefused_{false};
};

} // namespace opensu::app
