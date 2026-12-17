#include "power_events.hpp"

#include <array>
#include <cerrno>

#include <linux/netlink.h>
#include <sys/socket.h>
#include <unistd.h>

namespace opensu::device {

PowerEvents::PowerEvents() {
    fd_ = ::socket(AF_NETLINK, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, NETLINK_KOBJECT_UEVENT);
    if (fd_ < 0) {
        // No events: the battery is still read on the clock's minute tick.
        return;
    }
    sockaddr_nl address{};
    address.nl_family = AF_NETLINK;
    // The kernel's own uevents, which any user may hear.
    address.nl_groups = 1;
    if (::bind(fd_, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

PowerEvents::~PowerEvents() {
    if (fd_ >= 0) {
        ::close(fd_);
    }
}

bool PowerEvents::changed() {
    if (fd_ < 0) {
        return false;
    }
    bool power = false;
    std::array<char, 8192> buffer{};
    for (;;) {
        const ssize_t got = ::recv(fd_, buffer.data(), buffer.size(), 0);
        if (got <= 0) {
            // Drained (EAGAIN), or an overrun the next read recovers from: count it as a change.
            return power || (got < 0 && errno == ENOBUFS);
        }
        power = power || isPowerSupply({buffer.data(), static_cast<std::size_t>(got)});
    }
}

} // namespace opensu::device
