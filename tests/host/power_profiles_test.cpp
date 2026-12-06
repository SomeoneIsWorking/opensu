// PowerStation's power profiles against a fake busctl, and the armoury limits through the root
// helper against a fake /sys.
#include "host/power_profiles.hpp"
#include "support/test_main.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

using paintedwall::host::PowerLimit;
using paintedwall::host::PowerProfileState;
using paintedwall::host::Runner;
using paintedwall::launch::Captured;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

constexpr const char* card = "/org/shadowblip/Performance/GPU/card1";
constexpr const char* properties =
    R"({"type":"a{sv}","data":[{"MaxTdp":{"type":"d","data":3.0e+01},)"
    R"("PowerProfilesAvailable":{"type":"as","data":["quiet","balanced","performance"]},)"
    R"("PowerProfile":{"type":"s","data":"balanced"},"TDP":{"type":"d","data":1.5e+01},)"
    R"("MinTdp":{"type":"d","data":5.0e+00}}]})";

struct Station {
    std::vector<std::vector<std::string>> sets;

    Runner runner() {
        return [this](const std::string&,
                      const std::vector<std::string>& args) -> std::optional<Captured> {
            if (args[1] == "--list") {
                return Captured{0, "/org/shadowblip/Performance\n"
                                   "/org/shadowblip/Performance/GPU/card0\n"
                                   "/org/shadowblip/Performance/GPU/card1\n"
                                   "/org/shadowblip/Performance/GPU/card1/HDMI-A-1\n"};
            }
            if (args[2] == "call") {
                return args[4] == card ? Captured{0, properties} : Captured{1, "Unknown interface"};
            }
            sets.push_back(args);
            return Captured{0, ""};
        };
    }
};

std::vector<std::string> property(const char* name, const char* signature, const char* value) {
    return {"--system",
            "set-property",
            "org.shadowblip.PowerStation",
            card,
            "org.shadowblip.GPU.Card.TDP",
            name,
            signature,
            value};
}

void readsAndSets() {
    Station station;
    const auto profiles = paintedwall::host::makePowerStationProfiles(station.runner());
    expect(profiles != nullptr, "the card with a TDP interface is found");
    const auto state = profiles->read();
    expect(state && state->profile == "balanced" && state->profiles.size() == 3,
           "the profile and the ones to choose from are read");
    expect(state && state->limits == std::vector<PowerLimit>{{"limit", 15}},
           "PowerStation's one limit is read");
    expect(profiles->set("quiet").empty(), "a profile is set");
    expect(station.sets ==
               std::vector<std::vector<std::string>>{property("PowerProfile", "s", "quiet"),
                                                     property("Boost", "d", "0"),
                                                     property("TDP", "d", "10")},
           "quiet sets PowerStation's profile, no boost and a third of the most power");
    station.sets.clear();
    expect(profiles->set("performance").empty() &&
               station.sets.back() == property("TDP", "d", "30"),
           "performance gives all of it");
}

class FakeHelper final : public paintedwall::host::RootHelper {
  public:
    bool installed() const override {
        return isInstalled;
    }
    bool runs() const override {
        return isInstalled;
    }
    std::string installBlocker() const override {
        return {};
    }
    paintedwall::host::RootStep stage() override {
        return {};
    }
    paintedwall::host::InstallResult install() override {
        isInstalled = true;
        return {};
    }
    std::string ringLights(std::uint32_t /*rgb*/) override {
        return {};
    }
    std::string rainbow(int /*level*/) override {
        return {};
    }
    std::string power(const std::string& profile, int watts) override {
        powers.push_back(profile + " " + std::to_string(watts));
        return {};
    }

    bool isInstalled{false};
    std::vector<std::string> powers;
};

void write(const std::filesystem::path& file, const std::string& text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream{file} << text << '\n';
}

/// A /sys with the Ally's armoury limits and platform profiles.
std::filesystem::path armourySys() {
    const std::filesystem::path sys =
        std::filesystem::path{PAINTEDWALL_TEST_SCRATCH} / "power-profiles" / "sys";
    std::filesystem::remove_all(sys);
    const std::filesystem::path spl =
        sys / "class/firmware-attributes/asus-armoury/attributes/ppt_pl1_spl";
    write(spl / "min_value", "7");
    write(spl / "max_value", "30");
    write(spl / "current_value", "15");
    write(spl.parent_path() / "ppt_pl3_fppt/current_value", "27");
    write(sys / "firmware/acpi/platform_profile", "balanced");
    write(sys / "firmware/acpi/platform_profile_choices", "low-power quiet balanced performance");
    return sys;
}

void armouryLimitsGoThroughTheHelper() {
    const std::filesystem::path sys = armourySys();
    Station station;
    FakeHelper helper;
    const auto profiles = paintedwall::host::withArmouryLimits(
        helper, sys, paintedwall::host::makePowerStationProfiles(station.runner()));
    auto state = profiles->read();
    expect(state && state->helper == PowerProfileState::Helper::Wanted &&
               state->limits == std::vector<PowerLimit>{{"sustained", 15}, {"fast", 27}},
           "until the helper is installed it is wanted, the firmware's limits shown");
    expect(profiles->set("quiet").empty() && helper.powers.empty() && !station.sets.empty(),
           "and PowerStation sets the profile");
    helper.isInstalled = true;
    station.sets.clear();
    state = profiles->read();
    expect(state && state->helper == PowerProfileState::Helper::Installed &&
               state->profile == "balanced" &&
               state->profiles == std::vector<std::string>{"quiet", "balanced", "performance"} &&
               state->limits.size() == 2,
           "installed, the platform's profiles are read, those the helper takes, and a limit the "
           "firmware lacks is left out");
    expect(
        profiles->set("performance").empty() &&
            helper.powers == std::vector<std::string>{"performance 30"} && station.sets.empty(),
        "and the helper sets performance with all of the sustained limit, PowerStation left out");
    expect(profiles->set("quiet").empty() && helper.powers.back() == "quiet 10",
           "quiet takes a third");
}

void armouryWithoutPowerStation() {
    FakeHelper helper;
    const auto profiles = paintedwall::host::withArmouryLimits(helper, armourySys(), nullptr);
    const auto state = profiles->read();
    expect(state && state->helper == PowerProfileState::Helper::Wanted &&
               state->profile == "balanced",
           "the profile is read before the helper is installed");
    expect(!profiles->set("quiet").empty() && helper.powers.empty(),
           "but nothing sets it until the helper is allowed");
    expect(paintedwall::host::withArmouryLimits(
               helper, std::filesystem::path{PAINTEDWALL_TEST_SCRATCH} / "power-profiles" / "none",
               nullptr) == nullptr,
           "without the armoury limits it is PowerStation's, here none");
}

void wattsStayInRange() {
    expect(paintedwall::host::profileWatts("balanced", 5, 30) == 15, "balanced takes half");
    expect(paintedwall::host::profileWatts("quiet", 8, 15) == 8, "never below the least");
}

void hiddenRunsOnlyRead() {
    Station station;
    const auto profiles = paintedwall::host::makeReadOnlyPowerProfiles(
        paintedwall::host::makePowerStationProfiles(station.runner()), "changes are off");
    expect(profiles->read().has_value(), "a hidden run reads the profile");
    expect(profiles->set("quiet") == "changes are off", "and refuses to change it");
    expect(station.sets.empty(), "nothing is written");
}

void withoutPowerStation() {
    const auto profiles = paintedwall::host::makePowerStationProfiles(
        [](const std::string&, const std::vector<std::string>&) -> std::optional<Captured> {
            return Captured{1, "The name is not activatable"};
        });
    expect(profiles == nullptr, "no PowerStation, no power profile");
}

} // namespace

int main() try {
    readsAndSets();
    wattsStayInRange();
    hiddenRunsOnlyRead();
    withoutPowerStation();
    armouryLimitsGoThroughTheHelper();
    armouryWithoutPowerStation();
    std::puts("power_profiles: all checks passed");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
