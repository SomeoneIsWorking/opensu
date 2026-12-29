#include "uhid_device.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <system_error>
#include <utility>

#include <fcntl.h>
#include <linux/uhid.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include "lucent/log.h"

namespace opensu::gamepad {
namespace {

void send(int fd, const uhid_event& event, const char* what) {
    if (::write(fd, &event, sizeof(event)) != static_cast<ssize_t>(sizeof(event))) {
        throw std::system_error{errno, std::generic_category(), what};
    }
}

template <std::size_t N> void copyText(std::array<__u8, N>& to, const std::string& text) {
    std::copy_n(text.begin(), std::min(text.size(), N - 1), to.begin());
}

} // namespace

UhidDevice::UhidDevice(const Identity& identity, std::span<const std::uint8_t> descriptor,
                       Features features, Output output)
    : features_{std::move(features)}, output_{std::move(output)} {
    fd_ = ::open("/dev/uhid", O_RDWR | O_CLOEXEC);
    if (fd_ < 0) {
        throw std::system_error{errno, std::generic_category(), "open /dev/uhid"};
    }
    stop_ = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (stop_ < 0) {
        const int failed = errno;
        ::close(fd_);
        throw std::system_error{failed, std::generic_category(), "eventfd"};
    }
    uhid_event create{};
    create.type = UHID_CREATE2;
    uhid_create2_req& request = create.u.create2;
    std::array<__u8, sizeof(request.name)> name{};
    std::array<__u8, sizeof(request.phys)> phys{};
    copyText(name, identity.name);
    copyText(phys, identity.phys);
    std::array<__u8, sizeof(request.uniq)> uniq{};
    copyText(uniq, identity.uniq);
    std::ranges::copy(name, std::begin(request.name));
    std::ranges::copy(phys, std::begin(request.phys));
    std::ranges::copy(uniq, std::begin(request.uniq));
    request.rd_size = static_cast<__u16>(std::min(descriptor.size(), sizeof(request.rd_data)));
    std::copy_n(descriptor.begin(), request.rd_size, std::begin(request.rd_data));
    request.bus = identity.bus;
    request.vendor = identity.vendor;
    request.product = identity.product;
    request.version = identity.version;
    try {
        // The driver asks for feature reports while it binds, so they are answered from now on.
        thread_ = std::jthread{[this](const std::stop_token& stop) {
            serve(stop);
        }};
        send(fd_, create, "UHID_CREATE2");
    } catch (...) {
        stopServing();
        ::close(stop_);
        ::close(fd_);
        throw;
    }
}

UhidDevice::UhidDevice(int lent, Features features, Output output)
    : fd_{lent}, features_{std::move(features)}, output_{std::move(output)}, borrowed_{true} {
    stop_ = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (stop_ < 0) {
        const int failed = errno;
        ::close(fd_);
        throw std::system_error{failed, std::generic_category(), "eventfd"};
    }
    reclaim();
}

UhidDevice::~UhidDevice() {
    stopServing();
    if (!borrowed_) {
        uhid_event destroy{};
        destroy.type = UHID_DESTROY;
        [[maybe_unused]] const auto written = ::write(fd_, &destroy, sizeof(destroy));
    }
    ::close(stop_);
    ::close(fd_);
}

void UhidDevice::stopServing() {
    thread_.request_stop();
    const std::uint64_t one = 1;
    [[maybe_unused]] const auto woken = ::write(stop_, &one, sizeof(one));
    thread_ = {};
}

int UhidDevice::lend() {
    stopServing();
    std::uint64_t count = 0;
    [[maybe_unused]] const auto drained = ::read(stop_, &count, sizeof(count));
    return ::fcntl(fd_, F_DUPFD_CLOEXEC, 0);
}

void UhidDevice::reclaim() {
    thread_ = std::jthread{[this](const std::stop_token& stop) {
        serve(stop);
    }};
}

void UhidDevice::input(std::span<const std::uint8_t> report) {
    uhid_event event{};
    event.type = UHID_INPUT2;
    event.u.input2.size = static_cast<__u16>(std::min(report.size(), sizeof(event.u.input2.data)));
    std::copy_n(report.begin(), event.u.input2.size, std::begin(event.u.input2.data));
    send(fd_, event, "UHID_INPUT2");
}

void UhidDevice::serve(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        std::array<pollfd, 2> fds{pollfd{fd_, POLLIN, 0}, pollfd{stop_, POLLIN, 0}};
        if (::poll(fds.data(), fds.size(), -1) < 0) {
            if (errno == EINTR) {
                continue;
            }
            lucent::error("gamepad", "uhid poll: {}", std::generic_category().message(errno));
            return;
        }
        if (fds[1].revents != 0 || fds[0].revents == 0) {
            continue;
        }
        uhid_event event{};
        if (::read(fd_, &event, sizeof(event)) <= 0) {
            continue;
        }
        if (event.type == UHID_OUTPUT) {
            const std::size_t size =
                std::min<std::size_t>(event.u.output.size, sizeof(event.u.output.data));
            output_(std::span<const std::uint8_t>{event.u.output.data, size});
            continue;
        }
        if (event.type != UHID_GET_REPORT) {
            continue;
        }
        uhid_event reply{};
        reply.type = UHID_GET_REPORT_REPLY;
        reply.u.get_report_reply.id = event.u.get_report.id;
        const auto found = features_.find(event.u.get_report.rnum);
        if (event.u.get_report.rtype != UHID_FEATURE_REPORT || found == features_.end()) {
            reply.u.get_report_reply.err = EIO;
        } else {
            const std::vector<std::uint8_t>& bytes = found->second;
            reply.u.get_report_reply.size = static_cast<__u16>(bytes.size());
            std::ranges::copy(bytes, std::begin(reply.u.get_report_reply.data));
        }
        try {
            send(fd_, reply, "UHID_GET_REPORT_REPLY");
        } catch (const std::system_error& failure) {
            lucent::error("gamepad", "{}", failure.what());
        }
    }
}

} // namespace opensu::gamepad
