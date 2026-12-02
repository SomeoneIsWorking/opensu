#include "uinput_write.hpp"

#include <cerrno>
#include <system_error>

#include <linux/input.h>
#include <unistd.h>

namespace paintedwall::gamepad {

void writeUinput(int fd, const std::vector<PadEvent>& events) {
    std::vector<input_event> out(events.size());
    for (std::size_t i = 0; i < events.size(); ++i) {
        out[i].type = events[i].type;
        out[i].code = events[i].code;
        out[i].value = events[i].value;
    }
    const auto bytes = out.size() * sizeof(input_event);
    // uinput takes whole events or fails the write, so a short write cannot happen.
    if (!out.empty() && ::write(fd, out.data(), bytes) != static_cast<ssize_t>(bytes)) {
        throw std::system_error{errno, std::generic_category(), "write uinput"};
    }
}

} // namespace paintedwall::gamepad
