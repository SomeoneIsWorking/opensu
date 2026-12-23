#include "power_profiles.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <regex>
#include <sstream>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

#include "sysfs_file.hpp"

namespace opensu::host {
namespace {

using json = nlohmann::json;

constexpr const char* service = "org.shadowblip.PowerStation";
constexpr const char* tdpInterface = "org.shadowblip.GPU.Card.TDP";

/// The TDP interface's properties on `card`, or nothing when it has none.
std::optional<json> propertiesOf(const Runner& run, const std::string& card) {
    const std::optional<launch::Captured> out =
        run("busctl", {"--system", "--json=short", "call", service, card,
                       "org.freedesktop.DBus.Properties", "GetAll", "s", tdpInterface});
    if (!out || out->status != 0) {
        return std::nullopt;
    }
    const json answer = json::parse(out->output, nullptr, false);
    if (!answer.is_object() || !answer.contains("data") || !answer["data"].is_array() ||
        answer["data"].empty() || !answer["data"][0].is_object()) {
        return std::nullopt;
    }
    return answer["data"][0];
}

json valueOf(const json& properties, const char* name) {
    return properties.contains(name) ? properties[name].value("data", json{}) : json{};
}

std::optional<int> wattsOf(const json& properties, const char* name) {
    const json value = valueOf(properties, name);
    return value.is_number()
               ? std::optional<int>{static_cast<int>(std::lround(value.get<double>()))}
               : std::nullopt;
}

/// The platform's own profile that `profile` runs on.
std::string platformProfile(const std::string& profile) {
    return profile == balancedPlus ? "balanced" : profile;
}

/// Offers `balancedPlus` after balanced in `state`, and names it as the one in force when balanced
/// is with a sustained limit of `watts` nearest to its share of `low`..`high`.
void addBalancedPlus(PowerProfileState& state, std::optional<int> watts, std::optional<int> low,
                     std::optional<int> high) {
    const auto balanced = std::ranges::find(state.profiles, "balanced");
    if (balanced == state.profiles.end() || !low || !high || *low > *high) {
        return;
    }
    state.range = PowerRange{.lowest = *low, .highest = *high};
    const int under = profileWatts("balanced", *low, *high);
    const int plus = profileWatts(balancedPlus, *low, *high);
    if (plus <= under) {
        return;
    }
    state.profiles.insert(std::next(balanced), balancedPlus);
    if (state.profile == "balanced" && watts && *watts * 2 > under + plus &&
        *watts * 2 < plus + *high) {
        state.profile = balancedPlus;
    }
}

class PowerStationProfiles final : public PowerProfiles {
  public:
    PowerStationProfiles(Runner run, std::string card)
        : run_{std::move(run)}, card_{std::move(card)} {
    }

    std::optional<PowerProfileState> read() override {
        const std::optional<json> properties = propertiesOf(run_, card_);
        if (!properties) {
            return std::nullopt;
        }
        PowerProfileState state;
        const json profile = valueOf(*properties, "PowerProfile");
        const json available = valueOf(*properties, "PowerProfilesAvailable");
        if (!profile.is_string() || !available.is_array()) {
            return std::nullopt;
        }
        state.profile = profile.get<std::string>();
        if (const std::optional<int> watts = wattsOf(*properties, "TDP")) {
            state.limits.push_back({"limit", *watts});
        }
        for (const json& each : available) {
            if (each.is_string()) {
                state.profiles.push_back(each.get<std::string>());
            }
        }
        addBalancedPlus(state, wattsOf(*properties, "TDP"), wattsOf(*properties, "MinTdp"),
                        wattsOf(*properties, "MaxTdp"));
        return state;
    }

    std::string set(const std::string& profile) override {
        held_.reset();
        const std::optional<PowerRange> range = rangeNow();
        return range ? put(platformProfile(profile),
                           profileWatts(profile, range->lowest, range->highest))
                     : noRange;
    }

    std::string hold(int watts) override {
        if (held_ == watts) {
            return {};
        }
        const std::optional<PowerRange> range = rangeNow();
        std::string refused =
            range ? put("balanced", std::clamp(watts, range->lowest, range->highest)) : noRange;
        if (refused.empty()) {
            held_ = watts;
        }
        return refused;
    }

    std::string limit(const std::string& profile, int most) override {
        const std::optional<PowerRange> range = rangeNow();
        return range ? hold(std::min(profileWatts(profile, range->lowest, range->highest), most))
                     : noRange;
    }

  private:
    static constexpr const char* noRange = "PowerStation did not give the power limit's range";

    [[nodiscard]] std::optional<PowerRange> rangeNow() const {
        const std::optional<json> properties = propertiesOf(run_, card_);
        const std::optional<int> low =
            properties ? wattsOf(*properties, "MinTdp") : std::optional<int>{};
        const std::optional<int> high =
            properties ? wattsOf(*properties, "MaxTdp") : std::optional<int>{};
        return low && high && *low <= *high
                   ? std::optional{PowerRange{.lowest = *low, .highest = *high}}
                   : std::nullopt;
    }

    std::string put(const std::string& platform, int watts) {
        std::string refused = setProperty("PowerProfile", "s", platform, "set the power profile");
        if (!refused.empty()) {
            return refused;
        }
        // PowerStation derives Boost from a stale nb-wmi cache on ASUS armoury; a negative one cut
        // the Ally to 5 W.
        refused = setProperty("Boost", "d", "0", "set the power boost");
        if (!refused.empty()) {
            return refused;
        }
        return setProperty("TDP", "d", std::to_string(watts), "set the power limit");
    }

    std::string setProperty(const char* property, const char* signature, const std::string& value,
                            const std::string& what) {
        return refusalOf("busctl",
                         run_("busctl", {"--system", "set-property", service, card_, tdpInterface,
                                         property, signature, value}),
                         what);
    }

    Runner run_;
    std::string card_;
    /// The limit `hold` last set; nothing once a profile has set its own.
    std::optional<int> held_;
};

/// The profiles the root helper takes, in order.
constexpr std::array<const char*, 3> helperProfiles{"quiet", "balanced", "performance"};

/// The armoury limits by attribute, in the order they are shown.
constexpr std::array<std::pair<const char*, const char*>, 3> armouryLimits{{
    {"ppt_pl1_spl", "sustained"},
    {"ppt_pl2_sppt", "slow"},
    {"ppt_pl3_fppt", "fast"},
}};

class ArmouryPowerProfiles final : public PowerProfiles {
  public:
    ArmouryPowerProfiles(RootHelper& helper, const std::filesystem::path& sysRoot,
                         std::unique_ptr<PowerProfiles> fallback)
        : helper_{helper}, acpi_{sysRoot / "firmware/acpi"},
          attributes_{sysRoot / "class/firmware-attributes/asus-armoury/attributes"},
          fallback_{std::move(fallback)} {
    }

    std::optional<PowerProfileState> read() override {
        if (!helper_.runs() && fallback_) {
            std::optional<PowerProfileState> state = fallback_->read();
            if (state) {
                state->helper = PowerProfileState::Helper::Wanted;
                state->limits = limits();
            }
            return state;
        }
        PowerProfileState state;
        state.profile = firstLineOf(acpi_ / "platform_profile");
        state.helper = helper_.installed() ? PowerProfileState::Helper::Installed
                       : helper_.runs()    ? PowerProfileState::Helper::Older
                                           : PowerProfileState::Helper::Wanted;
        std::istringstream choices{firstLineOf(acpi_ / "platform_profile_choices")};
        for (std::string choice; choices >> choice;) {
            if (std::ranges::find(helperProfiles, choice) != helperProfiles.end()) {
                state.profiles.push_back(choice);
            }
        }
        if (state.profiles.empty()) {
            return std::nullopt;
        }
        state.limits = limits();
        const std::filesystem::path spl = attributes_ / armouryLimits[0].first;
        addBalancedPlus(state, watts(spl / "current_value"), watts(spl / "min_value"),
                        watts(spl / "max_value"));
        return state;
    }

    std::string set(const std::string& profile) override {
        if (!helper_.runs()) {
            return fallback_ ? fallback_->set(profile)
                             : "Allow " OPENSU_DISPLAY_NAME
                               "'s root helper to set the power profile";
        }
        const std::filesystem::path spl = attributes_ / armouryLimits[0].first;
        const std::optional<int> low = watts(spl / "min_value");
        const std::optional<int> high = watts(spl / "max_value");
        if (!low || !high || *low > *high) {
            return "the firmware did not give the power limit's range";
        }
        rangeKept_ = high;
        mostHeld_.reset();
        return helper_.power(platformProfile(profile), profileWatts(profile, *low, *high),
                             std::nullopt);
    }

    std::string keep(const std::string& profile) override {
        const std::filesystem::path spl = attributes_ / armouryLimits[0].first;
        const std::optional<int> low = watts(spl / "min_value");
        const std::optional<int> high = watts(spl / "max_value");
        const std::optional<int> now = watts(spl / "current_value");
        if (!helper_.runs() || !low || !high || !now || *low > *high) {
            return {};
        }
        const bool dropped = now == watts(spl / "default_value");
        const bool holds = *now == profileWatts(profile, *low, *high) &&
                           firstLineOf(acpi_ / "platform_profile") == platformProfile(profile);
        return sourceChanged(high) || (dropped && !holds) ? set(profile) : std::string{};
    }

    std::string hold(int watts) override {
        if (!helper_.runs()) {
            return fallback_ ? fallback_->hold(watts) : notAllowed;
        }
        return holdOn("balanced", watts, helper_.installed() ? std::optional{watts} : std::nullopt);
    }

    std::string limit(const std::string& profile, int most) override {
        if (!helper_.runs()) {
            return fallback_ ? fallback_->limit(profile, most) : notAllowed;
        }
        const std::filesystem::path spl = attributes_ / armouryLimits[0].first;
        const std::optional<int> low = watts(spl / "min_value");
        const std::optional<int> high = watts(spl / "max_value");
        const int own = low && high && *low <= *high ? profileWatts(profile, *low, *high) : most;
        if (helper_.installed()) {
            return holdOn(platformProfile(profile), std::min(own, most), most);
        }
        // An older helper gives the boosts their share of the sustained limit, so that one is
        // lowered until its boost is `most`.
        const int sustained = watts(spl / "default_value").value_or(1);
        const int boost =
            watts(attributes_ / armouryLimits[1].first / "default_value").value_or(sustained);
        return holdOn(platformProfile(profile),
                      std::min(own, most * sustained / std::max(boost, 1)), std::nullopt);
    }

  private:
    static constexpr const char* notAllowed =
        "Allow " OPENSU_DISPLAY_NAME "'s root helper to set the power limit";

    std::string holdOn(const std::string& platform, int limit, std::optional<int> most) {
        const std::filesystem::path spl = attributes_ / armouryLimits[0].first;
        const std::optional<int> low = watts(spl / "min_value");
        const std::optional<int> high = watts(spl / "max_value");
        if (!low || !high || *low > *high) {
            return "the firmware did not give the power limit's range";
        }
        const int wanted = std::clamp(limit, *low, *high);
        const bool holds = !sourceChanged(high) && mostHeld_ == most &&
                           watts(spl / "current_value") == wanted &&
                           firstLineOf(acpi_ / "platform_profile") == platform;
        rangeKept_ = high;
        mostHeld_ = most;
        return holds ? std::string{} : helper_.power(platform, wanted, most);
    }

    [[nodiscard]] static std::optional<int> watts(const std::filesystem::path& file) {
        const std::optional<std::int64_t> number = numberIn(file);
        return number ? std::optional{static_cast<int>(*number)} : std::nullopt;
    }

    /// Whether the charger went in or out since the limits were last set, or openSU has not set
    /// them yet. The driver keeps one set of limits for the charger and one for the battery, and
    /// shows the other set at once without giving it to the firmware, so what it shows may not be
    /// in force.
    [[nodiscard]] bool sourceChanged(std::optional<int> highest) const {
        return rangeKept_ != highest;
    }

    [[nodiscard]] std::vector<PowerLimit> limits() const {
        std::vector<PowerLimit> limits;
        for (const auto& [attribute, name] : armouryLimits) {
            if (const std::optional<int> watts =
                    numberIn(attributes_ / attribute / "current_value")) {
                limits.push_back({name, *watts});
            }
        }
        return limits;
    }

    RootHelper& helper_;
    std::filesystem::path acpi_;
    std::filesystem::path attributes_;
    std::unique_ptr<PowerProfiles> fallback_;
    /// The most the sustained limit could be when the profile was last set or kept.
    std::optional<int> rangeKept_;
    /// What the boosts were last held to; nothing while they have the firmware's share.
    std::optional<int> mostHeld_;
};

class ReadOnlyPowerProfiles final : public PowerProfiles {
  public:
    ReadOnlyPowerProfiles(std::unique_ptr<PowerProfiles> inner, std::string reason)
        : inner_{std::move(inner)}, reason_{std::move(reason)} {
    }
    std::optional<PowerProfileState> read() override {
        return inner_->read();
    }
    std::string set(const std::string& /*profile*/) override {
        return reason_;
    }
    std::string hold(int /*watts*/) override {
        return reason_;
    }
    std::string limit(const std::string& /*profile*/, int /*most*/) override {
        return reason_;
    }

  private:
    std::unique_ptr<PowerProfiles> inner_;
    std::string reason_;
};

} // namespace

int profileWatts(const std::string& profile, int minWatts, int maxWatts) {
    const int watts = profile == "quiet"        ? maxWatts / 3
                      : profile == "balanced"   ? maxWatts / 2
                      : profile == balancedPlus ? maxWatts * 3 / 4
                                                : maxWatts;
    return std::clamp(watts, minWatts, maxWatts);
}

std::unique_ptr<PowerProfiles> makePowerStationProfiles(Runner run) {
    const std::optional<launch::Captured> out =
        run("busctl", {"--system", "--list", "tree", service});
    if (!out || out->status != 0) {
        return nullptr;
    }
    const std::regex card{"^/org/shadowblip/Performance/GPU/card[0-9]+$"};
    std::istringstream lines{out->output};
    for (std::string line; std::getline(lines, line);) {
        if (std::regex_match(line, card) && propertiesOf(run, line)) {
            auto profiles = std::make_unique<PowerStationProfiles>(std::move(run), line);
            return profiles->read() ? std::move(profiles) : nullptr;
        }
    }
    return nullptr;
}

std::unique_ptr<PowerProfiles> withArmouryLimits(RootHelper& helper,
                                                 const std::filesystem::path& sysRoot,
                                                 std::unique_ptr<PowerProfiles> fallback) {
    std::error_code error;
    if (!std::filesystem::is_directory(
            sysRoot / "class/firmware-attributes/asus-armoury/attributes/ppt_pl1_spl", error)) {
        return fallback;
    }
    return std::make_unique<ArmouryPowerProfiles>(helper, sysRoot, std::move(fallback));
}

std::unique_ptr<PowerProfiles> makeReadOnlyPowerProfiles(std::unique_ptr<PowerProfiles> inner,
                                                         std::string reason) {
    return inner ? std::make_unique<ReadOnlyPowerProfiles>(std::move(inner), std::move(reason))
                 : nullptr;
}

} // namespace opensu::host
