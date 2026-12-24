// A remote player's pad answers the game's rumble at once, so a game that uploads an effect on the
// thread it reads its pad on is not held; and it plays their mapping, back buttons and chords
// that start with Guide or quick settings included.
#include "remote_pad.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <initializer_list>
#include <optional>
#include <system_error>

#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::test::expect;

void rumbleIsAnswered() {
    std::optional<opensu::gamepad::RemotePad> pad;
    try {
        pad.emplace(nullptr);
    } catch (const std::system_error& error) {
        std::printf("remote_pad: skipped, no uinput here: %s\n", error.what());
        return;
    }
    const int fd = ::open(pad->node().c_str(), O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        std::printf("remote_pad: skipped, %s is not openable\n", pad->node().c_str());
        return;
    }
    ff_effect effect{};
    effect.type = FF_RUMBLE;
    effect.id = -1;
    effect.u.rumble.strong_magnitude = 0x8000;
    effect.replay.length = 100;
    const auto start = std::chrono::steady_clock::now();
    const int uploaded = ::ioctl(fd, EVIOCSFF, &effect);
    const auto took = std::chrono::steady_clock::now() - start;
    expect(uploaded == 0 && effect.id >= 0, "the game's rumble effect is taken");
    expect(took < std::chrono::seconds{2}, "an effect upload is answered at once, not held");
    expect(::ioctl(fd, EVIOCRMFF, effect.id) == 0, "and its erase too");
    ::close(fd);
}

/// Whether the pad's node has `key` down.
bool down(int fd, unsigned key) {
    std::array<unsigned char, KEY_CNT / 8> keys{};
    return ::ioctl(fd, EVIOCGKEY(keys.size()), keys.data()) >= 0 &&
           (unsigned{keys.at(key / 8)} >> (key % 8) & 1U) != 0;
}

void mappingPlaysBackButtonsAndChords() {
    using opensu::gamepad::Button;
    std::optional<opensu::gamepad::RemotePad> pad;
    try {
        pad.emplace(nullptr);
    } catch (const std::system_error& error) {
        std::printf("remote_pad: skipped, no uinput here: %s\n", error.what());
        return;
    }
    const int fd = ::open(pad->node().c_str(), O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        std::printf("remote_pad: skipped, %s is not openable\n", pad->node().c_str());
        return;
    }
    const auto holding = [](std::initializer_list<Button> buttons) {
        opensu::gamepad::PadSnapshot held;
        for (const Button button : buttons) {
            held.buttons |= 1U << static_cast<unsigned>(button);
        }
        return held;
    };
    pad->setMapping({.buttons = {{Button::R1, {Button::X}}, {Button::L4, {Button::A}}},
                     .chords = {{{Button::Guide, Button::Y}, {Button::Guide}},
                                {{Button::QuickMenu, Button::A}, {Button::B}}}},
                    std::chrono::milliseconds{500});
    pad->follow(holding({Button::R1}));
    expect(down(fd, BTN_NORTH) && !down(fd, BTN_TR), "a mapped button sends its own");
    pad->follow(holding({Button::L4}));
    expect(down(fd, BTN_SOUTH) && !down(fd, BTN_NORTH), "a back button sends what it is mapped to");
    pad->follow(holding({Button::Guide}));
    expect(!down(fd, BTN_MODE) && !down(fd, BTN_SOUTH), "Guide alone stays from the game");
    pad->follow(holding({Button::Guide, Button::Y}));
    expect(down(fd, BTN_MODE) && !down(fd, BTN_WEST), "its chord gives the game Guide");
    pad->rest();
    expect(!down(fd, BTN_MODE), "and lets it go");
    pad->follow(holding({Button::QuickMenu, Button::A}));
    expect(down(fd, BTN_EAST) && !down(fd, BTN_SOUTH), "a chord whole in one state is a chord");
    ::close(fd);
}

} // namespace

int main() try {
    rumbleIsAnswered();
    mappingPlaysBackButtonsAndChords();
    std::printf("remote_pad: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
