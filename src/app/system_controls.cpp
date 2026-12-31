#include "system_controls.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <utility>

#include "idle_times.hpp"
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
constexpr const char* keepAwakeId = "system.keepAwake";
constexpr const char* screenOffAfterId = "system.screenOffAfter";
constexpr const char* suspendIdleId = "system.suspendIdle";
constexpr const char* scaleId = "system.scale";
constexpr const char* nightLightId = "system.nightLight";
constexpr const char* screenId = "system.screen";
constexpr std::string_view readingPrefix{"system.reading."};

/// The minutes offered until the untouched screen turns off; 0 for never.
constexpr std::array<int, 7> screenOffTimes{1, 2, 5, 10, 15, 30, 0};

std::string screenOffLabel(int minutes) {
    if (minutes == 0) {
        return "Never";
    }
    return "After " + std::to_string(minutes) + (minutes == 1 ? " minute" : " minutes");
}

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
      power_{{.profiles = services.powerProfiles,
              .sensors = services.sensors,
              .preferences = services.preferences,
              .onCharger = std::move(services.onCharger)},
             {.refused = hooks.refused, .allowRootHelper = std::move(hooks.allowRootHelper)}},
      sensors_{services.sensors}, preferences_{services.preferences}, lights_{services.lights},
      nightLight_{services.nightLight}, blocksSleep_{services.blocksSleep},
      turnsScreenOff_{services.turnsScreenOff}, suspendsGames_{services.suspendsGames},
      loginSession_{services.loginSession}, shownScreen_{std::move(services.shownScreen)},
      hooks_{std::move(hooks)} {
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
    const std::optional<host::PowerProfileState>& power = power_.state().get();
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
    power_.read();
    readSensors();
}

void SystemControls::poll(std::chrono::steady_clock::time_point now) {
    power_.poll(now);
}

void SystemControls::readSensors() {
    reading_.set(sensors_ != nullptr ? std::optional{sensors_->read()} : std::nullopt);
}

bool SystemControls::offered(SystemControl setting) const {
    const std::optional<host::PowerProfileState>& power = power_.state().get();
    switch (setting) {
    case SystemControl::Volume:
        // Without a mixer its row says why.
        return true;
    case SystemControl::Mute:
        return volume_.system().available();
    case SystemControl::Brightness:
        return brightness_.percent().has_value();
    case SystemControl::PowerProfile:
        return power_.offered();
    case SystemControl::KeepAwake:
        return blocksSleep_;
    case SystemControl::ScreenOffAfter:
        return turnsScreenOff_;
    case SystemControl::SuspendIdle:
        return suspendsGames_;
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
    case SystemControl::PowerProfile:
        return power_.rows();
    case SystemControl::KeepAwake:
        return {ui::makeToggle(keepAwakeId, "Keep awake",
                               "No sleep by itself. The screen still turns off", values.keepAwake)};
    case SystemControl::ScreenOffAfter:
        return {ui::makeChoice(screenOffAfterId, "Screen turns off",
                               "When nobody touches the machine. What runs goes on, and the "
                               "first touch only brings the screen back",
                               ui::optionsOf(screenOffTimes,
                                             offeredTime(screenOffTimes, values.screenOffAfter),
                                             screenOffLabel))};
    case SystemControl::SuspendIdle:
        return {ui::makeChoice(
            suspendIdleId, "Suspend idle games",
            "A game played on this device, once nobody has touched it for this long. It asks a "
            "minute before, and Resume goes on where it was",
            ui::optionsOf(idleGameTimes, offeredTime(idleGameTimes, values.suspendIdleHere),
                          idleGameLabel))};
    case SystemControl::Readings:
        return readingRows();
    case SystemControl::InterfaceSize:
        return {interfaceSizeRow(scaleId, values, shownScreen_())};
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
    } else if (PowerControl::owns(id)) {
        power_.run(id, step);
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
        values.screenOffAfter = ui::stepped(all, offeredTime(all, values.screenOffAfter), step);
        preferences_.save();
    } else if (id == suspendIdleId) {
        const std::vector<int> all{idleGameTimes.begin(), idleGameTimes.end()};
        values.suspendIdleHere = ui::stepped(all, offeredTime(all, values.suspendIdleHere), step);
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
    } else if (PowerControl::owns(id)) {
        power_.setLevel(id, level);
    } else if (id == volumeId) {
        refuse(volume_.setPercent(level));
    } else if (id == brightnessId) {
        refuse(brightness_.set(level));
    } else if (id == scaleId) {
        setInterfaceSize(preferences_, shownScreen_(), level);
        hooks_.applyLayout();
    }
}

void SystemControls::refuse(const std::string& reason) const {
    if (!reason.empty()) {
        hooks_.refused(reason);
    }
}

} // namespace opensu::app
