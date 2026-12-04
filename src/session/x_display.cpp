#include "x_display.hpp"

#include <array>
#include <cstddef>
#include <stdexcept>

#include "lucent/log.h"

namespace paintedwall::session {
namespace {

constexpr std::size_t errorTextSize = 128;

} // namespace

XDisplay::XDisplay(const std::string& name, std::string_view purpose)
    : purpose_{purpose}, display_{XOpenDisplay(name.empty() ? nullptr : name.c_str())} {
    if (display_ == nullptr) {
        throw std::runtime_error{"cannot open the X display " + name + " " + purpose_};
    }
    XSetErrorHandler(&XDisplay::onRequestError);
    XSetIOErrorHandler(&XDisplay::onIoError);
    XSetIOErrorExitHandler(display_, &XDisplay::onLost, this);
}

XDisplay::~XDisplay() {
    XCloseDisplay(display_);
}

int XDisplay::onRequestError(Display* display, XErrorEvent* error) {
    std::array<char, errorTextSize> text{};
    XGetErrorText(display, error->error_code, text.data(), static_cast<int>(text.size()));
    lucent::warn("session", "X request {} on {} failed: {} (resource {:#x})",
                 static_cast<int>(error->request_code), DisplayString(display), text.data(),
                 error->resourceid);
    return 0;
}

int XDisplay::onIoError(Display* /*display*/) {
    return 0;
}

void XDisplay::onLost(Display* display, void* self) {
    auto* owner = static_cast<XDisplay*>(self);
    owner->lost_ = true;
    lucent::warn("session", "the X display {} {} was lost", DisplayString(display),
                 owner->purpose_);
}

} // namespace paintedwall::session
