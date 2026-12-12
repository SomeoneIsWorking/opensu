// A remote player's pad answers the game's rumble at once, so a game that uploads an effect on the
// thread it reads its pad on is not held.
#include "remote_pad.hpp"

#include <chrono>
#include <cstdio>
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

} // namespace

int main() try {
    rumbleIsAnswered();
    std::printf("remote_pad: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
