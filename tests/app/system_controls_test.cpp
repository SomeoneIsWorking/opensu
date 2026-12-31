// The machine's own controls as Settings rows: what the machine lacks is not offered, and each
// row's change reaches its owner and is kept.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "host_fakes.hpp"
#include "settings/settings.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "system_controls.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;

class FakeProfiles final : public host::PowerProfiles {
  public:
    std::optional<host::PowerProfileState> read() override {
        return state;
    }
    std::string set(const std::string& profile) override {
        state.profile = profile;
        return {};
    }
    std::string keep(const std::string& profile) override {
        kept.push_back(profile);
        return keepRefusal;
    }
    std::string hold(int watts) override {
        held = watts;
        return {};
    }

    std::string limit(const std::string& profile, int watts) override {
        limited.emplace_back(profile, watts);
        return {};
    }

    int held{0};
    std::vector<std::pair<std::string, int>> limited;

    std::vector<std::string> kept;
    std::string keepRefusal;

    host::PowerProfileState state{.profile = "balanced",
                                  .profiles = {"quiet", "balanced", "performance"},
                                  .helper = host::PowerProfileState::Helper::Unused,
                                  .limits = {},
                                  .range = {}};
};

class FakeSensors final : public host::PerformanceSensors {
  public:
    host::PerformanceReading read() const override {
        return reading;
    }

    host::PerformanceReading reading;
};

struct Rig {
    explicit Rig(bool handheld = true)
        : scratch{OPENSU_TEST_SCRATCH, "quick-settings"},
          preferences{settings::Store{scratch.path() / "settings.json"},
                      [](const std::string&) {
                      }},
          volume{std::make_unique<test::FakeMixer>(), {}}, brightness{handheld ? &light : nullptr},
          lights{preferences, std::nullopt, nullptr, {}},
          quick{app::SystemControls::Services{.volume = volume,
                                              .brightness = brightness,
                                              .powerProfiles = handheld ? &profiles : nullptr,
                                              .sensors = handheld ? &sensors : nullptr,
                                              .preferences = preferences,
                                              .lights = lights,
                                              .nightLight = true,
                                              .blocksSleep = handheld,
                                              .turnsScreenOff = handheld,
                                              .suspendsGames = true,
                                              .loginSession = true,
                                              .onCharger =
                                                  [this] {
                                                      return charger;
                                                  },
                                              .shownScreen =
                                                  [this] {
                                                      return shown;
                                                  }},
                app::SystemControls::Hooks{.applyLayout =
                                               [this] {
                                                   ++layouts;
                                               },
                                           .refused =
                                               [](const std::string&) {
                                               },
                                           .allowRootHelper = {}}} {
        quick.read();
    }

    [[nodiscard]] bool offers(app::SystemControl control) const {
        return !quick.rows(control).empty();
    }
    [[nodiscard]] settings::Settings onDisk() const {
        return settings::Store{scratch.path() / "settings.json"}.load();
    }

    test::ScratchDir scratch;
    test::FakeBacklight light;
    FakeProfiles profiles;
    FakeSensors sensors;
    app::Preferences preferences;
    app::VolumeControl volume;
    app::BrightnessControl brightness;
    app::RingLightSettings lights;
    app::SystemControls quick;
    int layouts{0};
    std::optional<bool> charger;
    app::SizedScreen shown;
};

void offeredFollowsTheMachine() {
    Rig handheld;
    expect(handheld.offers(app::SystemControl::Brightness) &&
               handheld.offers(app::SystemControl::PowerProfile),
           "a backlight and PowerStation: their rows are offered");
    Rig desktop{false};
    expect(!desktop.offers(app::SystemControl::Brightness) &&
               !desktop.offers(app::SystemControl::PowerProfile) &&
               desktop.offers(app::SystemControl::Volume) &&
               desktop.offers(app::SystemControl::InterfaceSize),
           "no backlight and no PowerStation: those are left out, the rest stay");
}

void screenOffTimeIsKept() {
    Rig rig;
    expect(rig.offers(app::SystemControl::ScreenOffAfter) && rig.onDisk().screenOffAfter == 10,
           "the screen turns off after ten minutes unless told otherwise");
    rig.quick.run("system.screenOffAfter", -1);
    expect(rig.onDisk().screenOffAfter == 5, "a step back is the next shorter time");
    for (int step = 0; step < 4; ++step) {
        rig.quick.run("system.screenOffAfter", 1);
    }
    expect(rig.onDisk().screenOffAfter == 0, "Never ends the list");
    expect(!Rig{false}.offers(app::SystemControl::ScreenOffAfter),
           "a machine whose screen openSU cannot turn off has no such row");
}

void keepAwakeIsKept() {
    Rig rig;
    expect(rig.offers(app::SystemControl::KeepAwake) && !rig.onDisk().keepAwake,
           "Keep awake is offered, off at first");
    rig.quick.run("system.keepAwake", 1);
    expect(rig.onDisk().keepAwake, "turning it on is kept");
    rig.quick.run("system.keepAwake", 1);
    expect(!rig.onDisk().keepAwake, "and off again");
    expect(!Rig{false}.offers(app::SystemControl::KeepAwake),
           "not offered where sleep cannot be blocked");
}

/// The values of `rows`' Info rows, in order.
std::vector<std::string> valuesOf(const std::vector<ui::SettingsRow>& rows) {
    std::vector<std::string> values;
    for (const ui::SettingsRow& row : rows) {
        if (row.kind == ui::RowKind::Info) {
            values.push_back(row.label + " " + row.value);
        }
    }
    return values;
}

void readingsListWhatRunsNow() {
    Rig rig;
    rig.sensors.reading = host::PerformanceReading{.packageWatts = 16,
                                                   .batteryWatts = std::nullopt,
                                                   .cpuMhz = 3450,
                                                   .cpuCelsius = 57,
                                                   .gpuMhz = 800,
                                                   .gpuBusyPercent = 14,
                                                   .gpuCelsius = 56,
                                                   .gpuWatts = std::nullopt,
                                                   .fansRpm = {3300, 2800}};
    rig.profiles.state.limits = {{"sustained", 30}, {"slow", 43}, {"fast", 53}};
    rig.quick.read();
    expect(valuesOf(rig.quick.rows(app::SystemControl::Readings)) ==
               std::vector<std::string>{"Power draw 16 W", "CPU 3.4 GHz · 57 °C",
                                        "GPU 800 MHz · 14% · 56 °C", "Fans 3300 / 2800 rpm",
                                        "Sustained 30 W", "Slow boost 43 W", "Fast boost 53 W"},
           "the readings now, without a battery draw on the charger, then the limits in force");
    rig.sensors.reading.batteryWatts = 12;
    rig.quick.readSensors();
    expect(valuesOf(rig.quick.rows(app::SystemControl::Readings))[1] == "Battery draw 12 W",
           "a battery's draw shows once it is read again");
    Rig desktop{false};
    expect(!desktop.offers(app::SystemControl::Readings), "no sensors and no limits, no readings");
}

void eachScreenKeepsItsInterfaceSize() {
    Rig rig;
    const auto size = [&rig] {
        return rig.quick.rows(app::SystemControl::InterfaceSize).front().level;
    };
    rig.quick.setLevel("system.scale", 90);
    const app::SizedScreen panel = app::sizedScreenOf("panel", "eDP-1", "TL070FVXS01-0");
    const app::SizedScreen tv = app::sizedScreenOf("tv", "DP-2", "58UHD_LCD_TV");
    rig.shown = tv;
    expect(size() == 90, "a screen without its own takes the size set so far");
    rig.quick.setLevel("system.scale", 150);
    rig.shown = panel;
    expect(size() == 90, "a size set on the TV leaves the handheld's alone");
    rig.shown = tv;
    expect(size() == 150 && rig.onDisk().screenUiScales.at("tv") == 150, "and is kept for the TV");
}

void changesReachTheirOwners() {
    Rig rig;
    rig.quick.setLevel("system.volume", 70);
    expect(test::need(rig.volume.system().state(), "a volume").percent == 70,
           "Volume sets the mixer");
    rig.quick.run("system.mute", 0);
    expect(test::need(rig.volume.system().state(), "a volume").muted, "Mute mutes");
    rig.quick.setLevel("system.brightness", 30);
    expect(rig.light.level == 30, "Brightness sets the backlight");
    rig.quick.run("system.powerProfile", 1);
    expect(rig.profiles.state.profile == "performance", "Right on Power profile steps it");
    expect(rig.onDisk().powerProfile == "performance", "and the pick is saved");
    rig.quick.setLevel("system.scale", 120);
    expect(rig.onDisk().uiScale == 120 && rig.layouts == 1,
           "Interface size is kept and the screen follows");
    rig.quick.run("system.nightLight", 1);
    expect(rig.onDisk().nightLight == settings::NightLightChoice::Off, "Night light is kept");
    if (rig.offers(app::SystemControl::Screen)) {
        rig.quick.run("system.screen", 1);
        expect(rig.onDisk().portrait && rig.layouts == 2, "Screen turns it and the screen follows");
    }
}

void thePickedProfileIsKept() {
    Rig rig;
    const std::chrono::steady_clock::time_point start{std::chrono::hours{1}};
    rig.quick.poll(start);
    expect(rig.profiles.kept.empty(), "without a pick the machine's profile is left alone");
    rig.quick.run("system.powerProfile", 1);
    rig.quick.poll(start);
    rig.quick.poll(start + std::chrono::seconds{1});
    expect(rig.profiles.kept == std::vector<std::string>{"performance"},
           "a pick is kept every few seconds");
    rig.profiles.keepRefusal = "no";
    rig.quick.poll(start + std::chrono::seconds{10});
    rig.quick.poll(start + std::chrono::seconds{20});
    expect(rig.profiles.kept.size() == 2, "a refusal is not asked for again");
}

void heatHoldsEveryProfileDown() {
    Rig rig;
    rig.profiles.state.range = host::PowerRange{.lowest = 7, .highest = 30};
    rig.profiles.state.profile = "performance";
    rig.quick.read();
    std::chrono::steady_clock::time_point now{std::chrono::hours{1}};
    const auto play = [&](int celsius, int seconds) {
        rig.sensors.reading.cpuCelsius = celsius;
        for (int i = 0; i < seconds; ++i) {
            now += std::chrono::seconds{1};
            rig.quick.poll(now);
        }
    };
    play(70, 10);
    expect(rig.profiles.limited.empty(), "a cool chip is left alone");
    play(94, 7);
    expect(!rig.profiles.limited.empty() &&
               rig.profiles.limited.back() == std::pair<std::string, int>{"performance", 20},
           "a hot one gets less within seconds, though no profile was picked");
    play(94, 20);
    expect(rig.profiles.limited.back().second == 7, "and less until it cools");
    rig.quick.run("system.powerProfile", -1);
    expect(rig.profiles.limited.back() == std::pair<std::string, int>{"balanced", 7},
           "another profile is held down as well");
    rig.sensors.reading.packageWatts = 3;
    play(60, 60);
    expect(rig.profiles.state.profile == "balanced", "cooled, the profile has its own limit back");
    const std::vector<ui::SettingsRow> rows = rig.quick.rows(app::SystemControl::PowerProfile);
    expect(rows.size() == 2 && rows[1].id == "system.powerWarmest",
           "the warmest it may get is there on every profile");
    for (int step = 0; step < 10; ++step) {
        rig.quick.run("system.powerWarmest", 1);
        expect(rig.onDisk().powerCeiling.celsius >= 65 && rig.onDisk().powerCeiling.celsius <= 85,
               "and it cannot be turned off");
    }
}

void theBatteryHasAProfileOfItsOwn() {
    Rig rig;
    std::chrono::steady_clock::time_point now{std::chrono::hours{1}};
    const auto poll = [&rig, &now] {
        now += std::chrono::minutes{1};
        rig.quick.poll(now);
    };
    const std::size_t alone = rig.quick.rows(app::SystemControl::PowerProfile).size();
    rig.charger = true;
    expect(rig.quick.rows(app::SystemControl::PowerProfile).size() == alone + 1,
           "a machine with a battery has a second profile to pick");
    rig.quick.run("system.powerProfile", 1);
    rig.charger = false;
    poll();
    expect(rig.profiles.state.profile == "performance", "it is the same until one is picked");
    rig.charger = true;
    rig.quick.run("system.powerProfileOther", 1);
    expect(rig.onDisk().powerProfileOnBattery == "quiet" &&
               rig.profiles.state.profile == "performance",
           "the battery's is kept and nothing changes while plugged in");
    poll();
    rig.charger = false;
    poll();
    expect(rig.profiles.state.profile == "quiet", "unplugged, the battery's comes in force");
    rig.quick.run("system.powerProfile", 1);
    expect(rig.onDisk().powerProfile == "performance" &&
               rig.onDisk().powerProfileOnBattery == "balanced",
           "a pick on battery is the battery's");
    rig.charger = true;
    poll();
    expect(rig.profiles.state.profile == "performance", "plugged in, the charger's is back");
}

void aLimitOfThePlayersOwn() {
    Rig rig;
    rig.profiles.state.range = host::PowerRange{.lowest = 7, .highest = 30};
    rig.sensors.reading.packageWatts = 7;
    rig.quick.read();
    rig.quick.run("system.powerProfile", 2);
    expect(rig.onDisk().powerProfile == "fixed" && rig.profiles.held == 30,
           "Fixed limit starts at all the machine takes");
    rig.quick.setLevel("system.powerCeiling", 18);
    expect(rig.profiles.held == 18 && rig.onDisk().powerCeiling.watts == 18,
           "and holds the watts the player sets");
    rig.quick.run("system.powerProfile", 1);
    const std::vector<ui::SettingsRow> rows = rig.quick.rows(app::SystemControl::PowerProfile);
    expect(rig.onDisk().powerProfile == "adaptive" && rows.size() == 3 &&
               rows[2].id == "system.powerWarmest",
           "Adaptive adds the warmest it may get");
    std::chrono::steady_clock::time_point now{std::chrono::hours{1}};
    const auto play = [&](int wanted) {
        for (int i = 0; i < 20; ++i) {
            rig.sensors.reading.packageWatts = std::min(wanted, rig.profiles.held);
            now += std::chrono::seconds{5};
            rig.quick.poll(now);
        }
    };
    play(60);
    expect(rig.profiles.held == 18, "a heavy game gets the ceiling and no more");
    play(9);
    expect(rig.profiles.held > 9 && rig.profiles.held < 16, "a light one just above its draw");
    rig.sensors.reading.cpuCelsius = 88;
    rig.quick.run("system.powerWarmest", 1);
    expect(rig.onDisk().powerCeiling.celsius == 80, "the temperature is kept");
    play(60);
    expect(rig.profiles.held == 7, "past it the limit goes down");
}

} // namespace

int main() try {
    offeredFollowsTheMachine();
    keepAwakeIsKept();
    screenOffTimeIsKept();
    eachScreenKeepsItsInterfaceSize();
    changesReachTheirOwners();
    thePickedProfileIsKept();
    heatHoldsEveryProfileDown();
    theBatteryHasAProfileOfItsOwn();
    aLimitOfThePlayersOwn();
    readingsListWhatRunsNow();
    std::printf("system controls: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
