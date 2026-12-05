#include "ei_input.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <utility>

#include <libei.h>
#include <poll.h>

#include "lucent/log.h"

namespace paintedwall::session {
namespace {

/// The span of the fork's stream frame.
constexpr double pictureSpan = 65536.0;
/// The last point inside the span: a region holds its offset but not its offset plus its size.
constexpr double pictureLast = pictureSpan - 1.0;
/// libei's discrete scroll counts per wheel notch.
constexpr std::int32_t notchSteps = 120;

} // namespace

struct EiInput::Connection {
    ei* context{};
    ei_device* device{};
    bool emulating{};
    std::uint32_t sequence{};
    /// Whether anything was made since the last frame.
    bool pending{};
    /// The last absolute point asked for, sent again once the device is ready.
    std::optional<std::pair<double, double>> point;

    ~Connection() {
        dropDevice();
        ei_unref(context);
    }

    void dropDevice() {
        if (device != nullptr) {
            ei_device_unref(device);
        }
        device = nullptr;
        emulating = false;
    }

    /// Takes Gamescope's events: binds the seat it offers, keeps the device it adds and starts
    /// emulating on it once resumed.
    void pump() {
        ei_dispatch(context);
        while (ei_event* event = ei_get_event(context)) {
            switch (ei_event_get_type(event)) {
            case EI_EVENT_SEAT_ADDED:
                ei_seat_bind_capabilities(ei_event_get_seat(event), EI_DEVICE_CAP_POINTER,
                                          EI_DEVICE_CAP_POINTER_ABSOLUTE, EI_DEVICE_CAP_BUTTON,
                                          EI_DEVICE_CAP_SCROLL, EI_DEVICE_CAP_KEYBOARD, nullptr);
                break;
            case EI_EVENT_DEVICE_ADDED:
                if (device == nullptr) {
                    device = ei_device_ref(ei_event_get_device(event));
                }
                break;
            case EI_EVENT_DEVICE_RESUMED:
                if (ei_event_get_device(event) == device && !emulating) {
                    ei_device_start_emulating(device, ++sequence);
                    emulating = true;
                    lucent::info("session", "Gamescope's input emulation is ready");
                    if (point) {
                        absolute(point->first, point->second);
                        frame();
                    }
                }
                break;
            case EI_EVENT_DEVICE_PAUSED:
                if (ei_event_get_device(event) == device) {
                    emulating = false;
                }
                break;
            case EI_EVENT_DEVICE_REMOVED:
                if (ei_event_get_device(event) == device) {
                    dropDevice();
                }
                break;
            case EI_EVENT_DISCONNECT:
                lucent::warn("session", "Gamescope closed its input-emulation socket");
                dropDevice();
                break;
            default:
                break;
            }
            ei_event_unref(event);
        }
    }

    [[nodiscard]] bool ready() const {
        return device != nullptr && emulating;
    }

    void absolute(double x, double y) {
        ei_device_pointer_motion_absolute(device, std::clamp(x * pictureSpan, 0.0, pictureLast),
                                          std::clamp(y * pictureSpan, 0.0, pictureLast));
        pending = true;
    }

    void frame() {
        if (pending && ready()) {
            ei_device_frame(device, ei_now(context));
        }
        pending = false;
    }
};

EiInput::EiInput(const std::string& socket, const char* client)
    : connection_{std::make_unique<Connection>()} {
    connection_->context = ei_new_sender(nullptr);
    if (connection_->context == nullptr) {
        throw std::runtime_error{"cannot make a libei context"};
    }
    ei_configure_name(connection_->context, client);
    if (const int failed = ei_setup_backend_socket(connection_->context, socket.c_str());
        failed != 0) {
        throw std::runtime_error{"cannot reach Gamescope's input emulation at " + socket + ": " +
                                 std::strerror(-failed)};
    }
    connection_->pump();
}

bool EiInput::awaitReady(std::chrono::milliseconds limit) {
    const auto deadline = std::chrono::steady_clock::now() + limit;
    connection_->pump();
    while (!connection_->ready()) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now());
        if (left.count() <= 0) {
            return false;
        }
        pollfd events{ei_get_fd(connection_->context), POLLIN, 0};
        ::poll(&events, 1, static_cast<int>(left.count()));
        connection_->pump();
    }
    return true;
}

EiInput::~EiInput() = default;

void EiInput::move(double x, double y) {
    connection_->pump();
    connection_->point = {x, y};
    if (connection_->ready()) {
        connection_->absolute(x, y);
    }
}

void EiInput::nudge(int dx, int dy) {
    connection_->pump();
    if (connection_->ready()) {
        ei_device_pointer_motion(connection_->device, dx, dy);
        connection_->pending = true;
    }
}

void EiInput::button(unsigned button, bool down) {
    connection_->pump();
    if (connection_->ready()) {
        ei_device_button_button(connection_->device, button, down);
        connection_->pending = true;
    }
}

void EiInput::wheel(int notches) {
    connection_->pump();
    if (connection_->ready() && notches != 0) {
        // libei's y grows towards the player.
        ei_device_scroll_discrete(connection_->device, 0, -notches * notchSteps);
        connection_->pending = true;
    }
}

void EiInput::key(unsigned key, bool down) {
    connection_->pump();
    if (connection_->ready()) {
        ei_device_keyboard_key(connection_->device, key, down);
        connection_->pending = true;
    }
}

void EiInput::flush() {
    connection_->frame();
}

} // namespace paintedwall::session
