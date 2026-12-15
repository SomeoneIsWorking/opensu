#include "rumble_gain.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>

#include <fcntl.h>
#include <linux/input.h>
#include <unistd.h>

namespace opensu::gamepad {

int rumbleGain(int percent) noexcept {
    return std::clamp(percent, 0, 100) * 0xffff / 100;
}

int rumblePercent(int value) noexcept {
    return ((std::clamp(value, 0, 0xffff) * 100) + (0xffff / 2)) / 0xffff;
}

std::string writeRumbleGain(const std::filesystem::path& node, int percent) {
    const int fd = ::open(node.c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        return std::string{"cannot open it: "} + std::strerror(errno);
    }
    input_event event{};
    event.type = EV_FF;
    event.code = FF_GAIN;
    event.value = rumbleGain(percent);
    const ssize_t written = ::write(fd, &event, sizeof(event));
    const int error = errno;
    ::close(fd);
    if (written != static_cast<ssize_t>(sizeof(event))) {
        return std::string{"cannot write the gain: "} + std::strerror(error);
    }
    return {};
}

} // namespace opensu::gamepad
