#include "power_profiles.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <fstream>
#include <regex>
#include <sstream>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

namespace paintedwall::host {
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
        return state;
    }

    std::string set(const std::string& profile) override {
        const std::optional<json> properties = propertiesOf(run_, card_);
        const std::optional<int> low =
            properties ? wattsOf(*properties, "MinTdp") : std::optional<int>{};
        const std::optional<int> high =
            properties ? wattsOf(*properties, "MaxTdp") : std::optional<int>{};
        if (!low || !high || *low > *high) {
            return "PowerStation did not give the power limit's range";
        }
        std::string refused = setProperty("PowerProfile", "s", profile, "set the power profile");
        if (!refused.empty()) {
            return refused;
        }
        // PowerStation derives Boost from a stale nb-wmi cache on ASUS armoury; a negative one cut
        // the Ally to 5 W.
        refused = setProperty("Boost", "d", "0", "set the power boost");
        if (!refused.empty()) {
            return refused;
        }
        return setProperty("TDP", "d", std::to_string(profileWatts(profile, *low, *high)),
                           "set the power limit");
    }

  private:
    std::string setProperty(const char* property, const char* signature, const std::string& value,
                            const std::string& what) {
        return refusalOf("busctl",
                         run_("busctl", {"--system", "set-property", service, card_, tdpInterface,
                                         property, signature, value}),
                         what);
    }

    Runner run_;
    std::string card_;
};

/// The profiles the root helper takes, in order.
constexpr std::array<const char*, 3> helperProfiles{"quiet", "balanced", "performance"};

std::string firstLine(const std::filesystem::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

std::optional<int> numberIn(const std::filesystem::path& file) {
    const std::string line = firstLine(file);
    int value = 0;
    const auto [end, error] = std::from_chars(line.data(), line.data() + line.size(), value);
    return error == std::errc{} && end == line.data() + line.size() ? std::optional<int>{value}
                                                                    : std::nullopt;
}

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
        if (!helper_.installed() && fallback_) {
            std::optional<PowerProfileState> state = fallback_->read();
            if (state) {
                state->helper = PowerProfileState::Helper::Wanted;
                state->limits = limits();
            }
            return state;
        }
        PowerProfileState state{.profile = firstLine(acpi_ / "platform_profile"),
                                .helper = helper_.installed() ? PowerProfileState::Helper::Installed
                                                              : PowerProfileState::Helper::Wanted};
        std::istringstream choices{firstLine(acpi_ / "platform_profile_choices")};
        for (std::string choice; choices >> choice;) {
            if (std::ranges::find(helperProfiles, choice) != helperProfiles.end()) {
                state.profiles.push_back(choice);
            }
        }
        if (state.profiles.empty()) {
            return std::nullopt;
        }
        state.limits = limits();
        return state;
    }

    std::string set(const std::string& profile) override {
        if (!helper_.installed()) {
            return fallback_ ? fallback_->set(profile)
                             : "Allow Painted Wall's root helper to set the power profile";
        }
        const std::filesystem::path spl = attributes_ / armouryLimits[0].first;
        const std::optional<int> low = numberIn(spl / "min_value");
        const std::optional<int> high = numberIn(spl / "max_value");
        if (!low || !high || *low > *high) {
            return "the firmware did not give the power limit's range";
        }
        return helper_.power(profile, profileWatts(profile, *low, *high));
    }

  private:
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

  private:
    std::unique_ptr<PowerProfiles> inner_;
    std::string reason_;
};

} // namespace

int profileWatts(const std::string& profile, int minWatts, int maxWatts) {
    const int watts = profile == "quiet"      ? maxWatts / 3
                      : profile == "balanced" ? maxWatts / 2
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

} // namespace paintedwall::host
