// power_control — the power profile as Settings rows: the one for how the machine is powered now,
// the one for its other source, and what they hold. Besides the machine's own profiles
// (`host::PowerProfiles`) it offers Fixed limit, the player's own figure in watts, and Adaptive,
// which moves the limit under that figure and a temperature (`host::governedWatts`). `poll` keeps
// the pick in force, and every profile, picked or not, under the warmest the chip may get
// (`host::cooledWatts`).
#pragma once

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "host/performance_sensors.hpp"
#include "host/power_governor.hpp"
#include "host/power_profiles.hpp"
#include "observe/observable.hpp"
#include "preferences.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class PowerControl final {
  public:
    struct Services {
        /// Null without PowerStation or the armoury limits; nothing is offered.
        host::PowerProfiles* profiles;
        /// Null without the sensors; Adaptive is not offered.
        const host::PerformanceSensors* sensors;
        Preferences& preferences;
        /// Whether the machine is on its charger; nothing for one without a battery.
        std::function<std::optional<bool>()> onCharger;
    };

    struct Hooks {
        /// Tells the player why a change was refused.
        std::function<void(const std::string& text)> refused;
        /// Starts installing the root helper, which then sets the power limits itself.
        std::function<void()> allowRootHelper;
    };

    PowerControl(Services services, Hooks hooks);

    /// Reads the profile in force, which is slow. As a panel opens.
    void read();
    /// Every few seconds puts the player's pick back where the firmware dropped it or the charger
    /// went in or out, and moves Adaptive's limit.
    void poll(std::chrono::steady_clock::time_point now);
    /// The profile in force as last read, the player's own among the ones to choose from.
    [[nodiscard]] const observe::Observable<std::optional<host::PowerProfileState>>&
    state() const noexcept {
        return state_;
    }
    [[nodiscard]] bool offered() const;
    [[nodiscard]] std::vector<ui::SettingsRow> rows() const;
    [[nodiscard]] static bool owns(const std::string& id);
    void run(const std::string& id, int step);
    void setLevel(const std::string& id, int level);

  private:
    [[nodiscard]] bool onBattery() const;
    /// The profile the player picked for how the machine is powered now; empty without one.
    [[nodiscard]] const std::string& picked() const;
    /// The ceiling Fixed limit and Adaptive have for how the machine is powered now.
    [[nodiscard]] settings::PowerCeiling& ceiling() const;
    /// The limits that ceiling leaves within what the machine takes.
    [[nodiscard]] host::PowerRange allowed() const;
    /// Puts `profile` in force afresh; empty when done, else why not.
    std::string start(const std::string& profile);
    /// Keeps `profile` in force; empty when done, else why not.
    std::string keep(const std::string& profile);
    /// Lowers what the chip may take while it is too warm, and gives it back once it has cooled.
    void cool(std::chrono::steady_clock::time_point now);
    /// The profile in force: the player's pick, or the machine's own without one.
    [[nodiscard]] std::string inForce() const;
    /// What `profile` gives the chip while it is cool.
    [[nodiscard]] int wattsOf(const std::string& profile) const;
    /// Puts a changed ceiling in force and keeps it.
    void ceilingChanged();
    void stepProfile(int step);
    /// Keeps the profile `step` away for the way the machine is not powered now.
    void stepOtherProfile(int step);
    void addCeilingRows(const host::PowerProfileState& state,
                        std::vector<ui::SettingsRow>& rows) const;
    void refuse(const std::string& reason) const;

    host::PowerProfiles* profiles_;
    const host::PerformanceSensors* sensors_;
    Preferences& preferences_;
    std::function<std::optional<bool>()> onCharger_;
    Hooks hooks_;
    observe::Observable<std::optional<host::PowerProfileState>> state_;
    std::chrono::steady_clock::time_point nextKeep_;
    /// How the machine was powered when its profile was last seen to; unset before the first time.
    std::optional<bool> keptOnBattery_;
    /// Keeping the profile was refused; it is not tried again until the player picks one.
    bool keepRefused_{false};
    /// The limit Adaptive holds now; 0 before its first.
    int governed_{0};
    std::chrono::steady_clock::time_point nextCool_;
    /// The most the chip may take while it is too warm; 0 while it is not.
    int cap_{0};
    /// The profile `cap_` holds down.
    std::string capped_;
};

} // namespace opensu::app
