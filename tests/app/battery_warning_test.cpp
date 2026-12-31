// The battery is told of before it is empty, once at each level, on its charger too, and on the
// paired devices.
#include "app/battery_warning.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "support/test_main.hpp"

namespace {

using namespace std::chrono_literals;
using opensu::app::BatteryWarning;
using opensu::device::BatteryStatus;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

struct Machine {
    std::vector<opensu::ui::Notice> shown;
    std::vector<BatteryWarning::News> peers;
    int dropped{0};
    BatteryWarning::Clock::time_point now{};
    BatteryWarning warning{BatteryWarning::Hooks{.show =
                                                     [this](opensu::ui::Notice notice) {
                                                         shown.push_back(std::move(notice));
                                                     },
                                                 .drop =
                                                     [this](const std::string&) {
                                                         ++dropped;
                                                     },
                                                 .tellPeers =
                                                     [this](const BatteryWarning::News& news) {
                                                         peers.push_back(news);
                                                     }}};

    void at(int percent, bool charging = false, bool plugged = false) {
        now += 1min;
        warning.service(BatteryStatus{percent, charging, charging || plugged}, now);
    }
};

void aFallingBatteryIsToldTwice() {
    Machine machine;
    for (int percent = 100; percent > 0; --percent) {
        machine.at(percent);
    }
    expect(machine.shown.size() == 2 && machine.peers.size() == 2, "told at both levels, once");
    expect(machine.peers[0].percent == BatteryWarning::lowPercent &&
               machine.peers[1].percent == BatteryWarning::lastPercent,
           "as soon as each is reached");
    machine.at(1, true);
    expect(machine.dropped > 0, "the card goes once it charges");
    machine.at(80, true);
    machine.at(20);
    expect(machine.shown.size() == 3, "told again after a charge");
}

void aLooseChargerDoesNotRepeatIt() {
    Machine machine;
    for (int turn = 0; turn < 10; ++turn) {
        machine.at(20);
        machine.at(21, true);
    }
    expect(machine.shown.size() == 1, "a charge that comes and goes tells it once");
}

void aStartAtTheLastLevelIsToldOnce() {
    Machine machine;
    machine.at(9);
    machine.at(8);
    expect(machine.shown.size() == 1, "one card, not one for each level passed");
}

void drainingOnItsChargerIsTold() {
    Machine machine;
    for (int percent = 90; percent > 80; --percent) {
        machine.at(percent, false, true);
    }
    expect(machine.shown.size() == 1 && machine.peers.size() == 1 && machine.peers[0].plugged,
           "told once, far from empty");
    machine.at(80);
    for (int percent = 80; percent > 75; --percent) {
        machine.at(percent, false, true);
    }
    expect(machine.shown.size() == 2, "and again for the next charger");
}

void aPairedDeviceIsNamed() {
    Machine machine;
    machine.warning.received("Ally", {.percent = 12, .plugged = false});
    machine.warning.service(std::nullopt, machine.now);
    expect(machine.shown.size() == 1 &&
               machine.shown[0].heading.find("Ally") != std::string::npos,
           "shown here with its name, on a machine without a battery");
    expect(machine.peers.empty(), "and not passed on");
}

} // namespace

int main() try {
    aFallingBatteryIsToldTwice();
    aLooseChargerDoesNotRepeatIt();
    aStartAtTheLastLevelIsToldOnce();
    drainingOnItsChargerIsTold();
    aPairedDeviceIsNamed();
    std::puts("battery_warning: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
