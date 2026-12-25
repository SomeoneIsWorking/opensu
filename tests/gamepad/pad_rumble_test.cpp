// A game's rumble on a virtual pad: the effects it uploads and plays, the DualShock 4's output
// report, then the kernel's part: a game's effect on a virtual Xbox 360 pad and on a virtual
// DualShock 4, and the motors of a pad, here another virtual pad, playing what was taken.
#include "pad_rumble.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "check.hpp"
#include "dualshock4_report.hpp"
#include "evdev_pads.hpp"
#include "rumble_gain.hpp"
#include "scratch_dir.hpp"
#include "support/test_main.hpp"
#include "virtual_pad.hpp"

namespace {

using namespace std::chrono_literals;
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

/// Answers `pad`'s game as openSU does, for as long as it lives: a game's uploads, and the
/// erases closing its node makes, wait until answered.
class Answering {
  public:
    explicit Answering(VirtualPad& pad)
        : thread_{[this, &pad](const std::stop_token& stop) {
              while (!stop.stop_requested()) {
                  pollfd fd{pad.rumbleFd(), POLLIN, 0};
                  if (::poll(&fd, 1, 20) <= 0) {
                      continue;
                  }
                  if (std::optional<Rumble> rumble = pad.takeRumble(); rumble && !rumble->stops()) {
                      const std::lock_guard lock{mutex_};
                      played_ = rumble;
                  }
              }
          }} {
    }

    /// The first rumble that plays within `wait`.
    std::optional<Rumble> played(std::chrono::milliseconds wait = 2s) {
        const auto deadline = std::chrono::steady_clock::now() + wait;
        while (std::chrono::steady_clock::now() < deadline) {
            {
                const std::lock_guard lock{mutex_};
                if (played_) {
                    return played_;
                }
            }
            std::this_thread::sleep_for(5ms);
        }
        return std::nullopt;
    }

  private:
    std::mutex mutex_;
    std::optional<Rumble> played_;
    std::jthread thread_;
};

/// What a game does: uploads a rumble effect to `node` and plays it.
bool gamePlays(int fd, std::uint16_t strong, std::uint16_t weak) {
    ff_effect effect = rumbleEffect({.id = -1, .strong = strong, .weak = weak, .length = 500});
    if (ioctl(fd, EVIOCSFF, &effect) < 0) {
        return false;
    }
    const input_event play{
        .time = {}, .type = EV_FF, .code = static_cast<std::uint16_t>(effect.id), .value = 1};
    return ::write(fd, &play, sizeof(play)) == static_cast<ssize_t>(sizeof(play));
}

void anXbox360PadTakesTheGamesRumble() {
    VirtualPad pad;
    // The motors of a pad: here another virtual pad, which takes what they play.
    VirtualPad real;
    Answering padAnswers{pad};
    Answering realAnswers{real};
    const int game = ::open(pad.node().c_str(), O_RDWR | O_CLOEXEC);
    expect(game >= 0, "a game opens the virtual pad");
    expect(gamePlays(game, 0xc000, 0x3000), "the game's upload and play are answered");
    const std::optional<Rumble> rumble = padAnswers.played();
    expect(rumble == Rumble{.strong = 0xc000, .weak = 0x3000, .length = 500},
           "the pad takes the game's rumble");
    ::close(game);
    if (!rumble) {
        return;
    }
    PadMotors motors{real.node()};
    expect(motors.play(*rumble).empty(), "the motors play it");
    expect(realAnswers.played() == rumble, "the pad's motors get the same rumble");
}

/// A program's FF_GAIN on a pad: what the service plays its rumble at; a shell's pad has none.
void aServicePadTakesItsStrength() {
    VirtualPad served{VirtualPad::Kind::Xbox360, "event-rumble-test"};
    VirtualPad shell;
    for (VirtualPad* pad : {&served, &shell}) {
        const int program = ::open(pad->node().c_str(), O_RDWR | O_CLOEXEC);
        expect(program >= 0, "a program opens the pad");
        const input_event gain{.time = {}, .type = EV_FF, .code = FF_GAIN, .value = 0x8000};
        expect(::write(program, &gain, sizeof(gain)) == static_cast<ssize_t>(sizeof(gain)),
               "it sets the pad's gain");
        ::close(program);
        static_cast<void>(pad->takeRumble());
    }
    expect(served.strength() == 50, "the service pad's gain is its strength");
    expect(shell.strength() == 100, "a shell's pad carries no gain and stays at full");
}

/// A game that reads pads as the built-in runner does: it rumbles the one it names, at the strength
/// the player set, which its reader leaves alone.
void aReaderRumblesOnePad() {
    VirtualPad first{VirtualPad::Kind::Xbox360, "event-rumble-first"};
    VirtualPad second{VirtualPad::Kind::Xbox360, "event-rumble-second"};
    const opensu::test::ScratchDir inputs{OPENSU_TEST_SCRATCH, "pad_rumble"};
    for (const VirtualPad* pad : {&first, &second}) {
        expect(writeRumbleGain(pad->node(), 50).empty(), "the player's strength is set");
        std::filesystem::create_symlink(pad->node(), inputs.path() / pad->node().filename());
    }
    {
        Answering firstAnswers{first};
        Answering secondAnswers{second};
        EvdevPads reader{inputs.path(), std::nullopt, OwnVirtualPads::Read};
        const auto deadline = std::chrono::steady_clock::now() + 10s;
        while (reader.connected().size() < 2 && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(5ms);
        }
        const std::string node = second.node().filename().string();
        std::string named;
        for (const PadInfo& pad : reader.connected()) {
            if (pad.id.ends_with(node)) {
                named = pad.id;
            }
        }
        expect(!named.empty(), "the reader has the pad");
        const Rumble asked{.strong = 0xc000, .weak = 0x3000};
        reader.rumble(named, asked);
        expect(secondAnswers.played() == asked, "the pad named rumbles");
        expect(!firstAnswers.played(200ms), "the other does not");
    }
    expect(first.strength() == 50 && second.strength() == 50, "the player's strength stands");
}

void aDualShock4TakesTheGamesRumble() {
    VirtualPad pad{VirtualPad::Kind::DualShock4};
    const int game = ::open(pad.node().c_str(), O_RDWR | O_CLOEXEC);
    if (game < 0) {
        std::printf("pad_rumble: the DualShock 4's node is not open to this user\n");
        return;
    }
    Answering answers{pad};
    expect(gamePlays(game, 0xff00, 0x8000), "hid-playstation takes the game's effect");
    const std::optional<Rumble> rumble = answers.played();
    expect(rumble && rumble->strong == 0xffff && rumble->weak == 0x8080,
           "its output report carries the motors");
    ::close(game);
}

} // namespace

int main() try {
    effectsPlayTheLastPlayed();
    strengthScalesTheMotors();
    dualShock4OutputSetsTheMotors();
    if (::access("/dev/uinput", W_OK) != 0) {
        std::printf("pad_rumble: kernel part skipped, /dev/uinput is not writable\n");
        return 0;
    }
    anXbox360PadTakesTheGamesRumble();
    aServicePadTakesItsStrength();
    aReaderRumblesOnePad();
    if (::access("/dev/uhid", W_OK) == 0) {
        aDualShock4TakesTheGamesRumble();
    }
    std::printf("pad_rumble: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
