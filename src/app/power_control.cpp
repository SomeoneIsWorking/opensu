#include "power_control.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>
#include <utility>

#include "lucent/log.h"

namespace opensu::app {
namespace {

constexpr std::string_view prefix{"system.power"};
constexpr const char* profileId = "system.powerProfile";
constexpr const char* otherId = "system.powerProfileOther";
constexpr const char* wattsId = "system.powerCeiling";
constexpr const char* celsiusId = "system.powerWarmest";
constexpr const char* allowId = "system.powerAllow";
constexpr const char* helperId = "system.powerHelper";

constexpr std::chrono::seconds keepEvery{5};
/// Often enough that a game that starts hard is held before the chip is far past its limit.
constexpr std::chrono::seconds coolEvery{2};

/// openSU's own profiles that hold a limit in watts.
constexpr const char* fixedProfile = "fixed";
constexpr const char* adaptiveProfile = "adaptive";

/// The warmest a machine held in the hands may get. It has no "no limit".
constexpr std::array<int, 5> warmestOffered{65, 70, 75, 80, 85};
constexpr int warmestByItself = 75;

/// The label of the first choice for the battery: whatever is picked for the charger.
constexpr const char* sameProfile = "The same";

bool holdsWatts(const std::string& profile) {
    return profile == fixedProfile || profile == adaptiveProfile;
}

/// How a power profile reads.
std::string labelOf(const std::string& profile) {
    constexpr std::array<std::pair<std::string_view, const char*>, 6> labels{{
        {"quiet", "Quiet"},
        {"balanced", "Balanced"},
        {host::balancedPlus, "Balanced+"},
        {"performance", "Performance"},
        {fixedProfile, "Fixed limit"},
        {adaptiveProfile, "Adaptive"},
    }};
    const auto* const found = std::ranges::find(labels, std::string_view{profile},
                                                &std::pair<std::string_view, const char*>::first);
    return found == labels.end() ? profile : found->second;
}

std::string warmestLabel(int celsius) {
    return std::to_string(celsius) + " °C";
}

/// The temperature offered nearest under the saved one, which the settings file may hold as any.
int warmestOf(const settings::PowerCeiling& ceiling) {
    if (ceiling.celsius == 0) {
        return warmestByItself;
    }
    const auto above = std::ranges::upper_bound(warmestOffered, ceiling.celsius);
    return above == warmestOffered.begin() ? warmestOffered.front() : *(above - 1);
}

} // namespace

PowerControl::PowerControl(Services services, Hooks hooks)
    : profiles_{services.profiles}, sensors_{services.sensors}, preferences_{services.preferences},
      onCharger_{std::move(services.onCharger)}, hooks_{std::move(hooks)} {
}

void PowerControl::read() {
    std::optional<host::PowerProfileState> state =
        profiles_ != nullptr ? profiles_->read() : std::nullopt;
    if (state && state->range) {
        state->profiles.emplace_back(fixedProfile);
        if (sensors_ != nullptr && sensors_->read().packageWatts) {
            state->profiles.emplace_back(adaptiveProfile);
        }
        if (holdsWatts(picked()) && !keepRefused_) {
            state->profile = picked();
        }
    }
    if (state && heat_.watts() != 0) {
        // Held down for its heat, it is still the profile that was picked.
        state->profile = capped_;
    }
    state_.set(std::move(state));
}

bool PowerControl::onBattery() const {
    return onCharger_ && !onCharger_().value_or(true);
}

const std::string& PowerControl::picked() const {
    const settings::Settings& values = preferences_.values();
    return onBattery() && !values.powerProfileOnBattery.empty() ? values.powerProfileOnBattery
                                                                : values.powerProfile;
}

settings::PowerCeiling& PowerControl::ceiling() const {
    settings::Settings& values = preferences_.values();
    return onBattery() && !values.powerProfileOnBattery.empty() ? values.powerCeilingOnBattery
                                                                : values.powerCeiling;
}

host::PowerRange PowerControl::allowed() const {
    const std::optional<host::PowerProfileState>& state = state_.get();
    if (!state || !state->range) {
        return {};
    }
    host::PowerRange range = *state->range;
    if (const int watts = ceiling().watts; watts != 0) {
        range.highest = std::clamp(watts, range.lowest, range.highest);
    }
    return range;
}

std::string PowerControl::start(const std::string& profile) {
    // Adaptive climbs from the least, so a machine at rest is never handed the most.
    governed_ = 0;
    if (heat_.watts() != 0) {
        capped_ = profile;
    }
    return holdsWatts(profile) || heat_.watts() != 0 ? keep(profile) : profiles_->set(profile);
}

std::string PowerControl::keep(const std::string& profile) {
    if (!holdsWatts(profile)) {
        return heat_.watts() != 0 ? profiles_->limit(profile, heat_.watts())
                                  : profiles_->keep(profile);
    }
    const auto capped = [this](int watts) {
        return heat_.watts() != 0 ? std::min(watts, heat_.watts()) : watts;
    };
    if (!state_.get()) {
        read();
    }
    const host::PowerRange range = allowed();
    if (range.highest == 0) {
        return "the machine gave no range for its power limit";
    }
    if (profile == fixedProfile) {
        return profiles_->hold(capped(range.highest));
    }
    const int warmest = warmestOf(ceiling());
    governed_ =
        host::governedWatts(sensors_ != nullptr ? sensors_->read() : host::PerformanceReading{},
                            governed_, range, warmest);
    return profiles_->hold(capped(governed_));
}

std::string PowerControl::inForce() const {
    if (heat_.watts() != 0) {
        return capped_;
    }
    if (!picked().empty()) {
        return picked();
    }
    const std::optional<host::PowerProfileState>& state = state_.get();
    return state ? state->profile : std::string{};
}

int PowerControl::wattsOf(const std::string& profile) const {
    if (profile == adaptiveProfile && governed_ != 0) {
        return governed_;
    }
    if (holdsWatts(profile)) {
        return allowed().highest;
    }
    const std::optional<host::PowerProfileState>& state = state_.get();
    return state && state->range
               ? host::profileWatts(profile, state->range->lowest, state->range->highest)
               : 0;
}

void PowerControl::cool(std::chrono::steady_clock::time_point now) {
    if (sensors_ == nullptr || now < nextCool_) {
        return;
    }
    nextCool_ = now + coolEvery;
    if (!state_.get()) {
        read();
    }
    if (!state_.get() || !state_.get()->range) {
        return;
    }
    const std::string profile = inForce();
    const int before = heat_.watts();
    const int cap = heat_.next(sensors_->read(),
                               {.celsius = warmestOf(ceiling()),
                                .sustained = wattsOf(profile),
                                .lowest = state_.get()->range->lowest},
                               now);
    if (cap == before) {
        return;
    }
    capped_ = profile;
    std::string reason;
    if (holdsWatts(profile)) {
        const int own = wattsOf(profile);
        reason = profiles_->hold(cap != 0 ? std::min(own, cap) : own);
    } else {
        reason = cap != 0 ? profiles_->limit(profile, cap) : profiles_->set(profile);
    }
    lucent::info("power", "{} is held to {} W for its heat (0 is not held)", profile, cap);
    if (!reason.empty()) {
        keepRefused_ = true;
        lucent::warn("power", "the chip cannot be held to {} W for its heat: {}", cap, reason);
    }
    read();
}

void PowerControl::poll(std::chrono::steady_clock::time_point now) {
    if (profiles_ == nullptr || keepRefused_) {
        return;
    }
    cool(now);
    const std::string profile = picked();
    if (profile.empty() || keepRefused_ || now < nextKeep_) {
        return;
    }
    nextKeep_ = now + keepEvery;
    const bool battery = onBattery();
    const bool sourceChanged = keptOnBattery_ != battery;
    const bool another = sourceChanged && !preferences_.values().powerProfileOnBattery.empty();
    keptOnBattery_ = battery;
    if (sourceChanged && holdsWatts(profile)) {
        // The charger and the battery have a range each.
        read();
    }
    const int before = governed_;
    const std::string reason = another ? start(profile) : keep(profile);
    if (!reason.empty()) {
        keepRefused_ = true;
        lucent::warn("power", "the power profile {} cannot be kept: {}", profile, reason);
    }
    if (another || !reason.empty() || governed_ != before) {
        read();
    }
}

void PowerControl::stepProfile(int step) {
    const std::optional<host::PowerProfileState>& state = state_.get();
    if (profiles_ == nullptr || !state || state->profiles.empty()) {
        return;
    }
    const std::string next = ui::stepped(state->profiles, state->profile, step);
    const std::string reason = start(next);
    refuse(reason);
    if (reason.empty()) {
        settings::Settings& values = preferences_.values();
        (onBattery() && !values.powerProfile.empty() ? values.powerProfileOnBattery
                                                     : values.powerProfile) = next;
        keepRefused_ = false;
        keptOnBattery_ = onBattery();
        preferences_.save();
    }
    read();
}

void PowerControl::stepOtherProfile(int step) {
    const std::optional<host::PowerProfileState>& state = state_.get();
    if (!state || state->profiles.empty()) {
        return;
    }
    settings::Settings& values = preferences_.values();
    if (values.powerProfile.empty()) {
        values.powerProfile = state->profile;
    }
    if (onBattery()) {
        // The battery keeps the profile it has now.
        const std::string now = picked();
        values.powerProfile = ui::stepped(state->profiles, values.powerProfile, step);
        values.powerProfileOnBattery = now;
    } else {
        std::vector<std::string> choices{std::string{}};
        choices.insert(choices.end(), state->profiles.begin(), state->profiles.end());
        values.powerProfileOnBattery = ui::stepped(choices, values.powerProfileOnBattery, step);
    }
    keepRefused_ = false;
    preferences_.save();
}

void PowerControl::ceilingChanged() {
    preferences_.save();
    if (profiles_ != nullptr && holdsWatts(picked())) {
        const std::string reason = keep(picked());
        refuse(reason);
        keepRefused_ = !reason.empty();
        read();
    }
}

bool PowerControl::offered() const {
    const std::optional<host::PowerProfileState>& state = state_.get();
    return state && std::ranges::find(state->profiles, state->profile) != state->profiles.end();
}

void PowerControl::addCeilingRows(const host::PowerProfileState& state,
                                  std::vector<ui::SettingsRow>& rows) const {
    if (!state.range) {
        return;
    }
    if (holdsWatts(state.profile)) {
        const bool adaptive = state.profile == adaptiveProfile;
        rows.push_back(ui::makeSlider(wattsId, adaptive ? "At most" : "Limit",
                                      adaptive ? "It gives a game what it needs, up to this"
                                               : "What the chip may draw",
                                      ui::SliderRange{allowed().highest, state.range->lowest,
                                                      state.range->highest, 1, " W"}));
    }
    if (sensors_ != nullptr) {
        rows.push_back(ui::makeChoice(
            celsiusId, "Warmest", "A game gets less power when the chip is warmer, on any profile",
            ui::optionsOf(warmestOffered, warmestOf(ceiling()), warmestLabel)));
    }
}

std::vector<ui::SettingsRow> PowerControl::rows() const {
    const std::optional<host::PowerProfileState>& read = state_.get();
    if (!read || !offered()) {
        return {};
    }
    const host::PowerProfileState& state = *read;
    const settings::Settings& values = preferences_.values();
    ui::Options profiles;
    for (const std::string& profile : state.profiles) {
        if (profile == state.profile) {
            profiles.chosen = profiles.labels.size();
        }
        profiles.labels.push_back(labelOf(profile));
    }
    std::vector<ui::SettingsRow> rows{
        ui::makeChoice(profileId, "Power profile", {}, std::move(profiles))};
    addCeilingRows(state, rows);
    if (onCharger_ && onCharger_()) {
        const bool battery = onBattery();
        const std::string& other = battery ? values.powerProfile : values.powerProfileOnBattery;
        ui::Options others;
        if (!battery) {
            others.labels.emplace_back(sameProfile);
        }
        for (const std::string& profile : state.profiles) {
            if (profile == (other.empty() && battery ? state.profile : other)) {
                others.chosen = others.labels.size();
            }
            others.labels.push_back(labelOf(profile));
        }
        rows.push_back(ui::makeChoice(otherId, battery ? "When plugged in" : "On battery",
                                      "The power profile it changes to", std::move(others)));
    }
    using Helper = host::PowerProfileState::Helper;
    if (state.helper == Helper::Wanted) {
        rows.push_back(ui::makeRow(allowId, ui::RowKind::Action, "Power limits",
                                   "PowerStation sets them now. One administrator password "
                                   "lets " OPENSU_DISPLAY_NAME " set them itself",
                                   "Allow"));
    } else if (state.helper == Helper::Older) {
        rows.push_back(ui::makeRow(allowId, ui::RowKind::Action, "Power limits",
                                   "Set through an earlier helper. The new one keeps a warm game "
                                   "steadier, for one administrator password",
                                   "Update"));
    } else if (state.helper == Helper::Installed) {
        rows.push_back(ui::makeRow(helperId, ui::RowKind::Info, "Power limits",
                                   OPENSU_DISPLAY_NAME " sets them itself", "Installed"));
    }
    return rows;
}

bool PowerControl::owns(const std::string& id) {
    return id.starts_with(prefix);
}

void PowerControl::run(const std::string& id, int step) {
    if (id == allowId) {
        hooks_.allowRootHelper();
    } else if (id == profileId) {
        stepProfile(step);
    } else if (id == otherId) {
        stepOtherProfile(step);
    } else if (id == celsiusId) {
        const std::vector<int> all{warmestOffered.begin(), warmestOffered.end()};
        ceiling().celsius = ui::stepped(all, warmestOf(ceiling()), step);
        ceilingChanged();
    }
}

void PowerControl::setLevel(const std::string& id, int level) {
    const std::optional<host::PowerProfileState>& state = state_.get();
    if (id != wattsId || !state || !state->range) {
        return;
    }
    // At the machine's most it stays the most, whatever the charger's range is.
    ceiling().watts = level >= state->range->highest ? 0 : level;
    ceilingChanged();
}

void PowerControl::refuse(const std::string& reason) const {
    if (!reason.empty()) {
        hooks_.refused(reason);
    }
}

} // namespace opensu::app
