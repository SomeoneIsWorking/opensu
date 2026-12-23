#include "system_controls.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <utility>

#include "interface_size_setting.hpp"
#include "lucent/log.h"
#include "screen_orientation.hpp"
#include "settings/night_light_choice.hpp"

namespace opensu::app {
namespace {

using ui::RowKind;
using ui::SettingsRow;

constexpr std::string_view prefix{"system."};
constexpr const char* volumeId = "system.volume";
constexpr const char* volumeMissingId = "system.volumeMissing";
constexpr const char* muteId = "system.mute";
constexpr const char* brightnessId = "system.brightness";
constexpr const char* powerProfileId = "system.powerProfile";
constexpr const char* powerOtherId = "system.powerProfileOther";
constexpr const char* powerAllowId = "system.powerAllow";
constexpr const char* powerHelperId = "system.powerHelper";
constexpr const char* keepAwakeId = "system.keepAwake";
constexpr const char* screenOffAfterId = "system.screenOffAfter";
constexpr const char* scaleId = "system.scale";
constexpr const char* nightLightId = "system.nightLight";
constexpr const char* screenId = "system.screen";
constexpr std::string_view readingPrefix{"system.reading."};

constexpr std::chrono::seconds keepEvery{5};

/// The minutes offered until the untouched screen turns off; 0 for never.
constexpr std::array<int, 7> screenOffTimes{1, 2, 5, 10, 15, 30, 0};

/// The time offered nearest to the saved one, which the settings file may hold as any other.
int screenOffTimeOf(const settings::Settings& values) {
    if (values.screenOffAfter == 0) {
        return 0;
    }
    const auto end = screenOffTimes.end() - 1;
    const auto found = std::find_if(screenOffTimes.begin(), end, [&values](int minutes) {
        return minutes >= values.screenOffAfter;
    });
    return found == end ? *(end - 1) : *found;
}

std::string screenOffLabel(int minutes) {
    if (minutes == 0) {
        return "Never";
    }
    return "After " + std::to_string(minutes) + (minutes == 1 ? " minute" : " minutes");
}

/// How a power profile reads.
std::string profileLabel(const std::string& profile) {
    if (profile == "quiet") {
        return "Quiet";
    }
    if (profile == "balanced") {
        return "Balanced";
    }
    if (profile == host::balancedPlus) {
        return "Balanced+";
    }
    if (profile == "performance") {
        return "Performance";
    }
    return profile;
}

/// The label of the first choice for the battery: whatever is picked for the charger.
constexpr const char* sameProfile = "The same";

/// Joins the parts present with " · ".
std::string joined(const std::vector<std::string>& parts) {
    std::string text;
    for (const std::string& part : parts) {
        if (!part.empty()) {
            text += (text.empty() ? "" : " · ") + part;
        }
    }
    return text;
}

std::string with(const std::optional<int>& value, std::string_view unit) {
    return value ? std::to_string(*value) + std::string{unit} : std::string{};
}

/// "4.6 GHz" from MHz.
std::string gigahertz(const std::optional<int>& mhz) {
    constexpr int perGhz = 1000;
    constexpr int perTenth = 100;
    return mhz ? std::to_string(*mhz / perGhz) + "." + std::to_string(*mhz % perGhz / perTenth) +
                     " GHz"
               : std::string{};
}

struct LimitText {
    const char* name;
    const char* label;
    const char* note;
};

constexpr std::array<LimitText, 4> limitTexts{{
    {"sustained", "Sustained", "What the chip may draw for as long as it runs"},
    {"slow", "Slow boost", "Above the sustained limit for a short while"},
    {"fast", "Fast boost", "Above both for a moment"},
    {"limit", "Power limit", "The most the chip may draw"},
}};

} // namespace

SystemControls::SystemControls(Services services, Hooks hooks)
    : volume_{services.volume}, brightness_{services.brightness},
      powerProfiles_{services.powerProfiles}, sensors_{services.sensors},
      preferences_{services.preferences}, lights_{services.lights},
      nightLight_{services.nightLight}, blocksSleep_{services.blocksSleep},
      turnsScreenOff_{services.turnsScreenOff}, loginSession_{services.loginSession},
      onCharger_{std::move(services.onCharger)}, hooks_{std::move(hooks)} {
}

std::vector<ui::SettingsRow> SystemControls::readingRows() const {
    std::vector<SettingsRow> rows;
    const auto info = [&rows](const std::string& id, std::string label, std::string note,
                              std::string value) {
        if (!value.empty()) {
            rows.push_back(ui::makeRow(std::string{readingPrefix} + id, RowKind::Info,
                                       std::move(label), std::move(note), std::move(value)));
        }
    };
    if (reading_.get()) {
        const host::PerformanceReading& now = *reading_.get();
        rows.push_back(ui::makeHeading("Now"));
        info("power", "Power draw", "What the processor and its graphics draw together",
             with(now.packageWatts, " W"));
        info("battery", "Battery draw", "While it runs on its battery",
             with(now.batteryWatts, " W"));
        info("cpu", "CPU", "Clock and temperature",
             joined({gigahertz(now.cpuMhz), with(now.cpuCelsius, " °C")}));
        info("gpu", "GPU",
             now.gpuWatts ? "Clock, load, temperature and draw" : "Clock, load and temperature",
             joined({with(now.gpuMhz, " MHz"), with(now.gpuBusyPercent, "%"),
                     with(now.gpuCelsius, " °C"), with(now.gpuWatts, " W")}));
        std::string fans;
        for (const int rpm : now.fansRpm) {
            fans += (fans.empty() ? "" : " / ") + std::to_string(rpm);
        }
        info("fans", now.fansRpm.size() == 1 ? "Fan" : "Fans", "Speed",
             fans.empty() ? fans : fans + " rpm");
        if (rows.size() == 1) {
            rows.clear();
        }
    }
    const std::optional<host::PowerProfileState>& power = powerProfile_.get();
    if (power && !power->limits.empty()) {
        rows.push_back(ui::makeHeading("Limits"));
        for (const host::PowerLimit& limit : power->limits) {
            const auto text = std::ranges::find(limitTexts, limit.name, &LimitText::name);
            if (text != limitTexts.end()) {
                info(limit.name, text->label, text->note, std::to_string(limit.watts) + " W");
            }
        }
    }
    return rows;
}

void SystemControls::read() {
    brightness_.refresh();
    powerProfile_.set(powerProfiles_ != nullptr ? powerProfiles_->read() : std::nullopt);
    readSensors();
}

bool SystemControls::onBattery() const {
    return onCharger_ && !onCharger_().value_or(true);
}

const std::string& SystemControls::pickedProfile() const {
    const settings::Settings& values = preferences_.values();
    return onBattery() && !values.powerProfileOnBattery.empty() ? values.powerProfileOnBattery
                                                                : values.powerProfile;
}

void SystemControls::poll(std::chrono::steady_clock::time_point now) {
    const std::string& picked = pickedProfile();
    if (powerProfiles_ == nullptr || picked.empty() || keepRefused_ || now < nextKeep_) {
        return;
    }
    nextKeep_ = now + keepEvery;
    const bool battery = onBattery();
    const bool another =
        keptOnBattery_ != battery && !preferences_.values().powerProfileOnBattery.empty();
    keptOnBattery_ = battery;
    const std::string reason = another ? powerProfiles_->set(picked) : powerProfiles_->keep(picked);
    if (!reason.empty()) {
        keepRefused_ = true;
        lucent::warn("power", "the power profile {} cannot be kept: {}", picked, reason);
    } else if (another) {
        powerProfile_.set(powerProfiles_->read());
    }
}

void SystemControls::stepProfile(int step) {
    const std::optional<host::PowerProfileState>& power = powerProfile_.get();
    if (powerProfiles_ == nullptr || !power || power->profiles.empty()) {
        return;
    }
    const std::string picked = ui::stepped(power->profiles, power->profile, step);
    const std::string reason = powerProfiles_->set(picked);
    refuse(reason);
    if (reason.empty()) {
        settings::Settings& values = preferences_.values();
        (onBattery() && !values.powerProfile.empty() ? values.powerProfileOnBattery
                                                     : values.powerProfile) = picked;
        keepRefused_ = false;
        keptOnBattery_ = onBattery();
        preferences_.save();
    }
    powerProfile_.set(powerProfiles_->read());
}

void SystemControls::stepOtherProfile(int step) {
    const std::optional<host::PowerProfileState>& power = powerProfile_.get();
    if (!power || power->profiles.empty()) {
        return;
    }
    settings::Settings& values = preferences_.values();
    if (values.powerProfile.empty()) {
        values.powerProfile = power->profile;
    }
    if (onBattery()) {
        // The battery keeps the profile it has now.
        const std::string now = pickedProfile();
        values.powerProfile = ui::stepped(power->profiles, values.powerProfile, step);
        values.powerProfileOnBattery = now;
    } else {
        std::vector<std::string> choices{std::string{}};
        choices.insert(choices.end(), power->profiles.begin(), power->profiles.end());
        values.powerProfileOnBattery = ui::stepped(choices, values.powerProfileOnBattery, step);
    }
    keepRefused_ = false;
    preferences_.save();
}

void SystemControls::readSensors() {
    reading_.set(sensors_ != nullptr ? std::optional{sensors_->read()} : std::nullopt);
}

bool SystemControls::offered(SystemControl setting) const {
    const std::optional<host::PowerProfileState>& power = powerProfile_.get();
    switch (setting) {
    case SystemControl::Volume:
        // Without a mixer its row says why.
        return true;
    case SystemControl::Mute:
        return volume_.system().available();
    case SystemControl::Brightness:
        return brightness_.percent().has_value();
    case SystemControl::PowerProfile:
        return power && std::ranges::find(power->profiles, power->profile) != power->profiles.end();
    case SystemControl::KeepAwake:
        return blocksSleep_;
    case SystemControl::ScreenOffAfter:
        return turnsScreenOff_;
    case SystemControl::Readings:
        return reading_.get().has_value() || (power && !power->limits.empty());
    case SystemControl::InterfaceSize:
        return true;
    case SystemControl::NightLight:
        return nightLight_;
    case SystemControl::Screen:
        return screen_orientation::turnable();
    case SystemControl::StickLights:
        return !lights_.rows().empty();
    }
    return false;
}

std::vector<SettingsRow> SystemControls::rows(SystemControl setting) const {
    if (!offered(setting)) {
        return {};
    }
    const settings::Settings& values = preferences_.values();
    switch (setting) {
    case SystemControl::Volume: {
        const audio::SystemVolume& volume = volume_.system();
        if (!volume.available()) {
            return {ui::makeRow(volumeMissingId, RowKind::Info, "Volume", volume.unavailable(),
                                "Not available")};
        }
        const audio::VolumeState state = volume.state().value_or(audio::VolumeState{});
        return {ui::makeSlider(volumeId, "Volume", {},
                               ui::SliderRange{state.percent, 0, 100, audio::volumeStep})};
    }
    case SystemControl::Mute:
        return {ui::makeToggle(muteId, "Mute", {},
                               volume_.system().state().value_or(audio::VolumeState{}).muted)};
    case SystemControl::Brightness: {
        const std::optional<int> level = brightness_.percent();
        if (!level) {
            return {};
        }
        return {ui::makeSlider(brightnessId, "Brightness", {},
                               ui::SliderRange{*level, 1, 100, brightnessStep})};
    }
    case SystemControl::PowerProfile: {
        const std::optional<host::PowerProfileState>& power = powerProfile_.get();
        if (!power) {
            return {};
        }
        ui::Options profiles;
        for (const std::string& profile : power->profiles) {
            if (profile == power->profile) {
                profiles.chosen = profiles.labels.size();
            }
            profiles.labels.push_back(profileLabel(profile));
        }
        std::vector<ui::SettingsRow> rows{
            ui::makeChoice(powerProfileId, "Power profile", {}, std::move(profiles))};
        if (onCharger_ && onCharger_()) {
            const bool battery = onBattery();
            const std::string& other = battery ? values.powerProfile : values.powerProfileOnBattery;
            ui::Options others;
            if (!battery) {
                others.labels.emplace_back(sameProfile);
            }
            for (const std::string& profile : power->profiles) {
                if (profile == (other.empty() && battery ? power->profile : other)) {
                    others.chosen = others.labels.size();
                }
                others.labels.push_back(profileLabel(profile));
            }
            rows.push_back(ui::makeChoice(powerOtherId, battery ? "When plugged in" : "On battery",
                                          "The power profile it changes to", std::move(others)));
        }
        using Helper = host::PowerProfileState::Helper;
        if (power->helper == Helper::Wanted) {
            rows.push_back(ui::makeRow(powerAllowId, ui::RowKind::Action, "Power limits",
                                       "PowerStation sets them now. One administrator password "
                                       "lets " OPENSU_DISPLAY_NAME " set them itself",
                                       "Allow"));
        } else if (power->helper == Helper::Installed) {
            rows.push_back(ui::makeRow(powerHelperId, ui::RowKind::Info, "Power limits",
                                       OPENSU_DISPLAY_NAME " sets them itself", "Installed"));
        }
        return rows;
    }
    case SystemControl::KeepAwake:
        return {ui::makeToggle(keepAwakeId, "Keep awake",
                               "No sleep by itself. The screen still turns off", values.keepAwake)};
    case SystemControl::ScreenOffAfter:
        return {
            ui::makeChoice(screenOffAfterId, "Screen turns off",
                           "When nobody touches the machine. What runs goes on, and the "
                           "first touch only brings the screen back",
                           ui::optionsOf(screenOffTimes, screenOffTimeOf(values), screenOffLabel))};
    case SystemControl::Readings:
        return readingRows();
    case SystemControl::InterfaceSize:
        return {interfaceSizeRow(scaleId, values)};
    case SystemControl::NightLight:
        return {ui::makeChoice(nightLightId, "Night light",
                               loginSession_ ? "Warms the screen's colours at night"
                                             : "In session mode only; the desktop has its own",
                               ui::optionsOf(settings::allNightLightChoices, values.nightLight,
                                             [](settings::NightLightChoice choice) {
                                                 return std::string{settings::label(choice)};
                                             }))};
    case SystemControl::Screen:
        return {ui::makeChoice(screenId, "Screen", "Which way the interface stands",
                               ui::Options{{"Landscape", "Portrait"}, values.portrait ? 1U : 0U})};
    case SystemControl::StickLights:
        return lights_.rows();
    }
    return {};
}

bool SystemControls::owns(const std::string& id) {
    return id.starts_with(prefix) || RingLightSettings::owns(id);
}

void SystemControls::run(const std::string& id, int step) {
    settings::Settings& values = preferences_.values();
    if (RingLightSettings::owns(id)) {
        lights_.run(id, step);
    } else if (id == muteId) {
        refuse(volume_.toggleMute());
    } else if (id == powerAllowId) {
        hooks_.allowRootHelper();
    } else if (id == powerProfileId) {
        stepProfile(step);
    } else if (id == powerOtherId) {
        stepOtherProfile(step);
    } else if (id == nightLightId) {
        const std::vector<settings::NightLightChoice> all{settings::allNightLightChoices.begin(),
                                                          settings::allNightLightChoices.end()};
        values.nightLight = ui::stepped(all, values.nightLight, step);
        preferences_.save();
    } else if (id == keepAwakeId) {
        values.keepAwake = !values.keepAwake;
        preferences_.save();
    } else if (id == screenOffAfterId) {
        const std::vector<int> all{screenOffTimes.begin(), screenOffTimes.end()};
        values.screenOffAfter = ui::stepped(all, screenOffTimeOf(values), step);
        preferences_.save();
    } else if (id == screenId) {
        values.portrait = !values.portrait;
        preferences_.save();
        hooks_.applyLayout();
    }
}

void SystemControls::setLevel(const std::string& id, int level) {
    if (RingLightSettings::owns(id)) {
        lights_.setLevel(id, level);
    } else if (id == volumeId) {
        refuse(volume_.setPercent(level));
    } else if (id == brightnessId) {
        refuse(brightness_.set(level));
    } else if (id == scaleId) {
        setInterfaceSize(preferences_, level);
        hooks_.applyLayout();
    }
}

void SystemControls::refuse(const std::string& reason) const {
    if (!reason.empty()) {
        hooks_.refused(reason);
    }
}

} // namespace opensu::app
