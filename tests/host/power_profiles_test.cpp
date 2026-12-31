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

using opensu::host::balancedPlus;
using opensu::host::PowerLimit;
using opensu::host::PowerProfileState;
using opensu::host::Runner;
using opensu::launch::Captured;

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
    const auto profiles = opensu::host::makePowerStationProfiles(station.runner());
    expect(profiles != nullptr, "the card with a TDP interface is found");
    const auto state = profiles->read();
    expect(state && state->profile == "balanced" &&
               state->profiles ==
                   std::vector<std::string>{"quiet", "balanced", balancedPlus, "performance"},
           "the profile and the ones to choose from are read, openSU's own step among them");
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
    station.sets.clear();
    expect(profiles->set(balancedPlus).empty() &&
               station.sets.front() == property("PowerProfile", "s", "balanced") &&
               station.sets.back() == property("TDP", "d", "22"),
           "Balanced+ is balanced with three quarters of it");
}

class FakeHelper final : public opensu::host::RootHelper {
  public:
    bool installed() const override {
        return isInstalled;
    }
    bool runs() const override {
        return isInstalled || isOlder;
    }
    std::string version() const override {
        return "test";
    }
    std::string installBlocker() const override {
        return {};
    }
    opensu::host::RootStep stage() override {
        return {};
    }
    opensu::host::InstallResult install() override {
        isInstalled = true;
        return {};
    }
    std::string ringLights(std::uint32_t /*rgb*/) override {
        return {};
    }
    std::string rainbow(int /*level*/) override {
        return {};
    }
    std::string power(const std::string& profile, int watts, std::optional<int> most) override {
        powers.push_back(profile + " " + std::to_string(watts) +
                         (most ? " " + std::to_string(*most) : ""));
        return {};
    }
    std::string remoteLogins(bool /*allowed*/) override {
        return {};
    }
    std::string wifiScans(bool /*allowed*/) override {
        return {};
    }

    bool isInstalled{false};
    /// One an openSU before this one installed is in place.
    bool isOlder{false};
    std::vector<std::string> powers;
};

void write(const std::filesystem::path& file, const std::string& text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream{file} << text << '\n';
}

/// A /sys with the Ally's armoury limits and platform profiles.
std::filesystem::path armourySys() {
    const std::filesystem::path sys =
        std::filesystem::path{OPENSU_TEST_SCRATCH} / "power-profiles" / "sys";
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
    const auto profiles = opensu::host::withArmouryLimits(
        helper, sys, opensu::host::makePowerStationProfiles(station.runner()));
    auto state = profiles->read();
    expect(state && state->helper == PowerProfileState::Helper::Wanted &&
               state->limits == std::vector<PowerLimit>{{"sustained", 15}, {"fast", 27}},
           "until the helper is installed it is wanted, the firmware's limits shown");
    expect(profiles->set("quiet").empty() && helper.powers.empty() && !station.sets.empty(),
           "and PowerStation sets the profile");
    helper.isOlder = true;
    const std::filesystem::path attributes =
        sys / "class/firmware-attributes/asus-armoury/attributes";
    write(attributes / "ppt_pl1_spl/default_value", "30");
    write(attributes / "ppt_pl2_sppt/default_value", "43");
    state = profiles->read();
    expect(state && state->helper == PowerProfileState::Helper::Older &&
               profiles->limit("balanced", 19).empty() &&
               helper.powers == std::vector<std::string>{"balanced 13"},
           "a helper from before this openSU sets a sustained limit whose boost is the most");
    helper.powers.clear();
    helper.isInstalled = true;
    station.sets.clear();
    state = profiles->read();
    expect(state && state->helper == PowerProfileState::Helper::Installed &&
               state->profile == "balanced" &&
               state->profiles ==
                   std::vector<std::string>{"quiet", "balanced", balancedPlus, "performance"} &&
               state->limits.size() == 2,
           "installed, the platform's profiles are read, those the helper takes, and a limit the "
           "firmware lacks is left out");
    expect(
        profiles->set("performance").empty() &&
            helper.powers == std::vector<std::string>{"performance 30"} && station.sets.empty(),
        "and the helper sets performance with all of the sustained limit, PowerStation left out");
    expect(profiles->set("quiet").empty() && helper.powers.back() == "quiet 10",
           "quiet takes a third");
    expect(profiles->set(balancedPlus).empty() && helper.powers.back() == "balanced 22",
           "Balanced+ asks the helper for balanced with three quarters");
    write(sys / "class/firmware-attributes/asus-armoury/attributes/ppt_pl1_spl/current_value",
          "22");
    state = profiles->read();
    expect(state && state->profile == balancedPlus, "which reads back as Balanced+");
    write(sys / "class/firmware-attributes/asus-armoury/attributes/ppt_pl1_spl/current_value",
          "30");
    state = profiles->read();
    expect(state && state->profile == "balanced", "the firmware's own limit does not");
    write(sys / "class/firmware-attributes/asus-armoury/attributes/ppt_pl1_spl/current_value",
          "22");
    expect(profiles->hold(22).empty() && helper.powers.back() == "balanced 22 22",
           "a held limit is the boosts' as well");
    const std::size_t asked = helper.powers.size();
    expect(state && state->range == opensu::host::PowerRange{.lowest = 7, .highest = 30} &&
               profiles->hold(22).empty() && helper.powers.size() == asked,
           "a limit that already holds is not set again");
    expect(profiles->hold(18).empty() && helper.powers.back() == "balanced 18 18" &&
               profiles->hold(99).empty() && helper.powers.back() == "balanced 30 99",
           "a player's own limit is set on balanced, within the firmware's range");
    expect(profiles->limit("balanced", 19).empty() && helper.powers.back() == "balanced 15 19" &&
               profiles->limit("performance", 19).empty() &&
               helper.powers.back() == "performance 19 19",
           "a held profile keeps its sustained limit where that is lower");
    write(sys / "firmware/acpi/platform_profile", "performance");
    state = profiles->read();
    expect(state && state->profile == "performance", "no other profile does, whatever its limit");
}

void theFirmwaresLimitsGiveWayToThePick() {
    const std::filesystem::path sys = armourySys();
    const std::filesystem::path spl =
        sys / "class/firmware-attributes/asus-armoury/attributes/ppt_pl1_spl";
    write(spl / "default_value", "30");
    FakeHelper helper;
    helper.isInstalled = true;
    const auto profiles = opensu::host::withArmouryLimits(helper, sys, nullptr);
    expect(profiles->keep("balanced").empty() &&
               helper.powers == std::vector<std::string>{"balanced 15"},
           "the pick is set once at the start, whatever the driver shows");
    expect(profiles->keep("balanced").empty() && helper.powers.size() == 1,
           "a pick in force is left alone");
    write(spl / "current_value", "18");
    expect(profiles->keep("balanced").empty() && helper.powers.size() == 1,
           "and so is a limit another program set");
    write(spl / "current_value", "30");
    expect(profiles->keep("balanced").empty() &&
               helper.powers == std::vector<std::string>{"balanced 15", "balanced 15"},
           "the firmware's default is replaced by the pick's limit");
    write(spl / "current_value", "15");
    write(spl / "max_value", "25");
    write(spl / "default_value", "25");
    expect(profiles->keep("balanced").empty() && helper.powers.back() == "balanced 12",
           "off the charger the pick's limit is the battery range's");
    write(spl / "current_value", "12");
    const std::size_t sets = helper.powers.size();
    expect(profiles->keep("balanced").empty() && helper.powers.size() == sets,
           "and it is set once");
    write(spl / "current_value", "15");
    write(spl / "max_value", "30");
    write(spl / "default_value", "30");
    expect(profiles->keep("balanced").empty() && helper.powers.size() == sets + 1 &&
               helper.powers.back() == "balanced 15",
           "back on the charger its limit is set again, though the driver already shows it");
    write(spl / "max_value", "25");
    write(spl / "default_value", "25");
    write(spl / "current_value", "12");
    expect(profiles->hold(12).empty() && helper.powers.size() == sets + 2 &&
               helper.powers.back() == "balanced 12 12",
           "and so is a held limit");
    write(spl / "current_value", "25");
    expect(profiles->keep("performance").empty() && helper.powers.back() == "performance 25",
           "another platform profile than the pick's is put right with it");
}

void armouryWithoutPowerStation() {
    FakeHelper helper;
    const auto profiles = opensu::host::withArmouryLimits(helper, armourySys(), nullptr);
    const auto state = profiles->read();
    expect(state && state->helper == PowerProfileState::Helper::Wanted &&
               state->profile == "balanced",
           "the profile is read before the helper is installed");
    expect(!profiles->set("quiet").empty() && helper.powers.empty(),
           "but nothing sets it until the helper is allowed");
    expect(opensu::host::withArmouryLimits(
               helper, std::filesystem::path{OPENSU_TEST_SCRATCH} / "power-profiles" / "none",
               nullptr) == nullptr,
           "without the armoury limits it is PowerStation's, here none");
}

void wattsStayInRange() {
    expect(opensu::host::profileWatts("balanced", 5, 30) == 15, "balanced takes half");
    expect(opensu::host::profileWatts(balancedPlus, 5, 30) == 22, "Balanced+ takes three quarters");
    expect(opensu::host::profileWatts("quiet", 8, 15) == 8, "never below the least");
}

void hiddenRunsOnlyRead() {
    Station station;
    const auto profiles = opensu::host::makeReadOnlyPowerProfiles(
        opensu::host::makePowerStationProfiles(station.runner()), "changes are off");
    expect(profiles->read().has_value(), "a hidden run reads the profile");
    expect(profiles->set("quiet") == "changes are off", "and refuses to change it");
    expect(station.sets.empty(), "nothing is written");
}

void withoutPowerStation() {
    const auto profiles = opensu::host::makePowerStationProfiles(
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
    theFirmwaresLimitsGiveWayToThePick();
    armouryWithoutPowerStation();
    std::puts("power_profiles: all checks passed");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
