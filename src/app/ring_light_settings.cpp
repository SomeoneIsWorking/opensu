#include "ring_light_settings.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>
#include <utility>

#include "lucent/log.h"

namespace opensu::app {
namespace {

constexpr const char* colourId = "lights.colour";
constexpr const char* brightnessId = "lights.brightness";
constexpr const char* allowId = "lights.allow";

struct Named {
    std::string_view name;
    device::RingColour colour;
};

constexpr std::array<Named, 9> palette{{
    {"White", {255, 255, 255}},
    {"Red", {255, 0, 0}},
    {"Orange", {255, 96, 0}},
    {"Yellow", {255, 200, 0}},
    {"Green", {0, 255, 0}},
    {"Cyan", {0, 255, 255}},
    {"Blue", {0, 0, 255}},
    {"Purple", {160, 0, 255}},
    {"Pink", {255, 0, 160}},
}};

constexpr std::string_view off{"Off"};
constexpr std::string_view leave{"As the system set them"};
constexpr std::string_view rainbowName{"Rainbow"};
/// Where Rainbow stands among the choices: after leave, off and the palette.
constexpr std::size_t rainbowAt = 2 + palette.size();

/// Leave, off, then the palette when a colour can be set and Rainbow when the helper can run it;
/// `settings` spells leave as empty.
std::vector<std::string> choices(bool colourful, bool rainbow) {
    std::vector<std::string> labels{std::string{leave}, std::string{off}};
    if (colourful) {
        for (const Named& each : palette) {
            labels.emplace_back(each.name);
        }
    }
    if (colourful && rainbow) {
        labels.emplace_back(rainbowName);
    }
    return labels;
}

std::size_t chosenOf(const std::string& saved) {
    if (saved.empty()) {
        return 0;
    }
    if (saved == off) {
        return 1;
    }
    if (saved == rainbowName) {
        return rainbowAt;
    }
    const auto at = std::ranges::find(palette, saved, &Named::name);
    return at == palette.end() ? 0 : 2 + static_cast<std::size_t>(at - palette.begin());
}

std::string nameOf(std::size_t chosen) {
    if (chosen == 0) {
        return {};
    }
    if (chosen == 1) {
        return std::string{off};
    }
    return chosen == rainbowAt ? std::string{rainbowName} : std::string{palette[chosen - 2].name};
}

/// The controller's rainbow level, 1 to 3, for a brightness in percent.
int rainbowLevel(int percent) {
    return std::clamp((std::clamp(percent, 0, 100) * 3 + 99) / 100, 1, 3);
}

/// `colour` at `percent`, packed 0xRRGGBB.
std::uint32_t scaled(device::RingColour colour, int percent) {
    const auto channel = [percent](std::uint8_t value) {
        return static_cast<std::uint32_t>(value * std::clamp(percent, 0, 100) / 100);
    };
    return (channel(colour.red) << 16U) | (channel(colour.green) << 8U) | channel(colour.blue);
}

} // namespace

RingLightSettings::RingLightSettings(Preferences& preferences,
                                     std::optional<device::RingLights> lights,
                                     host::RootHelper* helper, Hooks hooks)
    : preferences_{preferences}, lights_{std::move(lights)}, helper_{helper},
      hooks_{std::move(hooks)} {
    applySaved();
}

bool RingLightSettings::throughHelper() const {
    return lights_ && !lights_->colours() && helper_ != nullptr;
}

bool RingLightSettings::colourful() const {
    return lights_ && (lights_->colours() || (throughHelper() && helper_->runs()));
}

bool RingLightSettings::rainbow() const {
    return lights_ && lights_->rogAlly() && helper_ != nullptr && helper_->installed();
}

std::vector<ui::SettingsRow> RingLightSettings::rows() const {
    std::vector<ui::SettingsRow> rows;
    if (!lights_) {
        return rows;
    }
    const settings::Settings& values = preferences_.values();
    const std::vector<std::string> labels = choices(colourful(), rainbow());
    std::size_t chosen = chosenOf(values.ringLightColour);
    if (chosen >= labels.size()) {
        chosen = 0;
    }
    rows.push_back(ui::makeChoice(colourId, "Stick lights", "The rings around the sticks",
                                  ui::Options{.labels = labels, .chosen = chosen}));
    if (chosen >= 2) {
        rows.push_back(ui::makeSlider(brightnessId, "Stick light brightness", {},
                                      ui::SliderRange{values.ringLightBrightness, 5, 100, 5}));
    }
    if (helper_ != nullptr && !helper_->installed() && (throughHelper() || lights_->rogAlly())) {
        if (helper_->runs()) {
            rows.push_back(ui::makeRow(allowId, ui::RowKind::Action, "Stick light rainbow",
                                       OPENSU_DISPLAY_NAME
                                       "'s root helper needs updating, with one "
                                       "administrator password",
                                       "Update"));
        } else if (throughHelper()) {
            rows.push_back(ui::makeRow(allowId, ui::RowKind::Action, "Stick light colours",
                                       "This handheld's driver can only turn them off. One "
                                       "administrator password lets " OPENSU_DISPLAY_NAME
                                       " set a colour",
                                       "Allow"));
        } else {
            rows.push_back(ui::makeRow(allowId, ui::RowKind::Action, "Stick light rainbow",
                                       "The controller's own rainbow. One administrator password "
                                       "lets " OPENSU_DISPLAY_NAME " set it",
                                       "Allow"));
        }
    }
    return rows;
}

bool RingLightSettings::owns(const std::string& id) {
    return id == colourId || id == brightnessId || id == allowId;
}

void RingLightSettings::run(const std::string& id, int step) {
    if (id == allowId) {
        hooks_.allowColours();
        return;
    }
    if (id != colourId) {
        return;
    }
    const int count = static_cast<int>(choices(colourful(), rainbow()).size());
    const int from =
        std::min(static_cast<int>(chosenOf(preferences_.values().ringLightColour)), count - 1);
    const auto to =
        static_cast<std::size_t>(((from + (step == 0 ? 1 : step)) % count + count) % count);
    preferences_.values().ringLightColour = nameOf(to);
    preferences_.save();
    applySaved();
}

void RingLightSettings::setLevel(const std::string& id, int level) {
    if (id != brightnessId) {
        return;
    }
    preferences_.values().ringLightBrightness = std::clamp(level, 5, 100);
    preferences_.save();
    applySaved();
}

void RingLightSettings::applySaved() {
    if (helper_ != nullptr) {
        found_.set({.runs = helper_->runs(), .installed = helper_->installed()});
    }
    const settings::Settings& values = preferences_.values();
    const std::size_t chosen = chosenOf(values.ringLightColour);
    if (!lights_ || dark_ || chosen == 0) {
        return;
    }
    std::string why;
    if (chosen == rainbowAt) {
        why =
            rainbow() ? helper_->rainbow(rainbowLevel(values.ringLightBrightness)) : std::string{};
        if (!why.empty()) {
            hooks_.refused(why);
        }
        return;
    }
    const device::RingColour colour =
        chosen == 1 ? device::RingColour{} : palette[chosen - 2].colour;
    const int percent = chosen == 1 ? 0 : values.ringLightBrightness;
    if (!throughHelper()) {
        why = lights_->set(colour, percent);
    } else if (helper_->runs()) {
        why = helper_->ringLights(scaled(colour, percent));
    } else if (chosen == 1) {
        // The kernel's files turn the lights off even where they carry no colour.
        why = lights_->set(colour, 0);
    }
    if (!why.empty()) {
        hooks_.refused(why);
    }
}

void RingLightSettings::setDark(bool dark) {
    if (!lights_ || dark == dark_) {
        return;
    }
    dark_ = dark;
    std::string why;
    if (dark) {
        levelBefore_ = lights_->level();
        why = lights_->setLevel(0);
    } else if (levelBefore_) {
        why = lights_->setLevel(*levelBefore_);
    }
    if (!why.empty()) {
        lucent::warn("lights", "the stick lights cannot be turned {}: {}", dark ? "off" : "on",
                     why);
    }
    applySaved();
}

} // namespace opensu::app
