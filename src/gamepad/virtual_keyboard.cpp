#include "virtual_keyboard.hpp"

#include <algorithm>
#include <cerrno>
#include <string>
#include <system_error>

#include <fcntl.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "uinput_write.hpp"
#include "virtual_pad.hpp"

namespace paintedwall::gamepad {
namespace {

void check(int result, const char* what) {
    if (result < 0) {
        throw std::system_error{errno, std::generic_category(), what};
    }
}

} // namespace

VirtualKeyboard::VirtualKeyboard() {
    fd_ = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    check(fd_, "open /dev/uinput");
    try {
        check(ioctl(fd_, UI_SET_EVBIT, EV_KEY), "UI_SET_EVBIT EV_KEY");
        // Every keyboard key, so it reads as a whole keyboard.
        for (int key = KEY_ESC; key < BTN_MISC; ++key) {
            check(ioctl(fd_, UI_SET_KEYBIT, key), "UI_SET_KEYBIT");
        }
        check(ioctl(fd_, UI_SET_PHYS, std::string{VirtualPad::phys}.c_str()), "UI_SET_PHYS");
        uinput_setup setup{};
        setup.id.bustype = BUS_VIRTUAL;
        std::copy_n(name.begin(), std::min(name.size(), sizeof(setup.name) - 1), setup.name);
        check(ioctl(fd_, UI_DEV_SETUP, &setup), "UI_DEV_SETUP");
        check(ioctl(fd_, UI_DEV_CREATE), "UI_DEV_CREATE");
    } catch (...) {
        ::close(fd_);
        throw;
    }
}

VirtualKeyboard::~VirtualKeyboard() {
    ioctl(fd_, UI_DEV_DESTROY);
    ::close(fd_);
}

void VirtualKeyboard::write(const std::vector<PadEvent>& events) {
    writeUinput(fd_, events);
}

} // namespace paintedwall::gamepad
