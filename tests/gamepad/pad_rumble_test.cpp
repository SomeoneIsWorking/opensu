// A game's rumble on a virtual pad: the effects it uploads and plays, their strength, and the
// DualShock 4's output report.
#include "pad_rumble.hpp"

#include <array>
#include <chrono>
#include <cstdio>

#include <linux/input.h>

#include "check.hpp"
#include "dualshock4_report.hpp"
#include "rumble_gain.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu::gamepad;
using opensu::test::expect;

/// A rumble effect's fields, named at each call.
struct EffectFields {
    std::int16_t id;
    std::uint16_t strong;
    std::uint16_t weak;
    std::uint16_t length;
};

ff_effect rumbleEffect(const EffectFields& rumble) {
    ff_effect effect{};
    effect.type = FF_RUMBLE;
    effect.id = rumble.id;
    effect.u.rumble.strong_magnitude = rumble.strong;
    effect.u.rumble.weak_magnitude = rumble.weak;
    effect.replay.length = rumble.length;
    return effect;
}

void effectsPlayTheLastPlayed() {
    RumbleEffects effects;
    expect(
        !effects.upload(rumbleEffect({.id = 0, .strong = 0x8000, .weak = 0x4000, .length = 200})),
        "an upload alone plays nothing");
    expect(!effects.play(3, 1), "an effect never uploaded plays nothing");
    expect(effects.play(0, 1) == Rumble{.strong = 0x8000, .weak = 0x4000, .length = 200},
           "playing it sets the motors");
    expect(effects.upload(rumbleEffect({.id = 0, .strong = 0xffff, .weak = 0, .length = 200})) ==
               Rumble{.strong = 0xffff, .weak = 0, .length = 200},
           "updating the one playing sets them again");
    expect(!effects.upload(rumbleEffect({.id = 1, .strong = 1, .weak = 1, .length = 0})),
           "another upload changes nothing");
    expect(effects.play(1, 2) == Rumble{.strong = 1, .weak = 1, .length = 0, .count = 2},
           "the last one played wins, with its count");
    expect(!effects.play(0, 0), "stopping one not playing changes nothing");
    expect(effects.play(1, 0) == Rumble{}, "stopping the one playing stops the motors");
    effects.play(1, 1);
    expect(effects.erase(1) == Rumble{}, "erasing the one playing stops them");
    expect(!effects.play(1, 1), "and it is gone");
}

void strengthScalesTheMotors() {
    const Rumble full{.strong = 0xffff, .weak = 0x8000, .length = 300, .count = 2};
    expect(atStrength(full, 100) == full, "full strength leaves it");
    expect(atStrength(full, 50) ==
               Rumble{.strong = 0x7fff, .weak = 0x3fff, .length = 300, .count = 2},
           "half strength halves both motors, keeping its length and count");
    expect(atStrength(full, 0).stops(), "0% stops them");
}

void dualShock4OutputSetsTheMotors() {
    std::array<std::uint8_t, 32> output{0x05, 0x01, 0, 0, 0x40, 0xff};
    expect(DualShock4Report::rumbleOf(output) == Rumble{.strong = 0xffff, .weak = 0x4040},
           "left is strong, right is weak, a byte each");
    output[1] = 0x02;
    expect(!DualShock4Report::rumbleOf(output), "a report for the lights alone sets none");
    output[0] = 0x11;
    output[1] = 0x01;
    expect(!DualShock4Report::rumbleOf(output), "another report sets none");
}

} // namespace

int main() try {
    effectsPlayTheLastPlayed();
    strengthScalesTheMotors();
    dualShock4OutputSetsTheMotors();
    std::printf("pad_rumble: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
