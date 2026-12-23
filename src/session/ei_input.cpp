#include "ei_input.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include <libei.h>
#include <poll.h>

#include "lucent/log.h"

namespace opensu::session {
namespace {

/// The span of the fork's stream frame.
constexpr double pictureSpan = 65536.0;
/// The last point inside the span: a region holds its offset but not its offset plus its size.
constexpr double pictureLast = pictureSpan - 1.0;
/// libei's discrete scroll counts per wheel notch.
constexpr std::int32_t notchSteps = 120;

} // namespace

struct EiInput::Connection {
    /// Connects to the libei socket `socket` (relative to XDG_RUNTIME_DIR unless absolute).
    Connection(const std::string& socket, const std::string& client)
        : name{socket}, context{ei_new_sender(nullptr)} {
        if (context == nullptr) {
            throw std::runtime_error{"cannot make a libei context"};
        }
        ei_configure_name(context, client.c_str());
        if (const int failed = ei_setup_backend_socket(context, socket.c_str()); failed != 0) {
            ei_unref(context);
            throw std::runtime_error{"cannot reach Gamescope's input emulation at " + socket +
                                     ": " + std::strerror(-failed)};
        }
    }
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    Connection(Connection&&) = delete;
    Connection& operator=(Connection&&) = delete;

    std::string name;
    ei* context;
    ei_device* device{};
    bool emulating{};
    bool closed{};
    std::uint32_t sequence{};
    /// Whether anything was made since the last frame.
    bool pending{};
    /// The last absolute point asked for, sent again once the device is ready.
    std::optional<std::pair<double, double>> point;

    ~Connection() {
        dropDevice();
        ei_unref(context);
    }

    [[nodiscard]] bool lost() const noexcept {
        return closed;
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
                    lucent::info("session", "Gamescope's input emulation at {} is ready", name);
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
                lucent::warn("session", "Gamescope closed its input-emulation socket {}", name);
                closed = true;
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

EiInput::EiInput(const display::GameDisplaySource& display, const char* client)
    : connection_{display, &display::GameDisplay::eiSocket, client} {
    connection_->pump();
}

bool EiInput::awaitReady(std::chrono::milliseconds limit) {
    const auto deadline = std::chrono::steady_clock::now() + limit;
    Connection& connection = connection_.get();
    connection.pump();
    while (!connection.ready()) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now());
        if (left.count() <= 0 || connection.lost()) {
            return false;
        }
        pollfd events{ei_get_fd(connection.context), POLLIN, 0};
        ::poll(&events, 1, static_cast<int>(left.count()));
        connection.pump();
    }
    return true;
}

EiInput::~EiInput() = default;

void EiInput::move(double x, double y) {
    Connection& connection = connection_.get();
    connection.pump();
    connection.point = {x, y};
    if (connection.ready()) {
        connection.absolute(x, y);
    }
}

void EiInput::nudge(int dx, int dy) {
    Connection& connection = connection_.get();
    connection.pump();
    if (connection.ready()) {
        ei_device_pointer_motion(connection.device, dx, dy);
        connection.pending = true;
    }
}

void EiInput::button(unsigned button, bool down) {
    Connection& connection = connection_.get();
    connection.pump();
    if (connection.ready()) {
        ei_device_button_button(connection.device, button, down);
        connection.pending = true;
    }
}

void EiInput::wheel(int notches) {
    Connection& connection = connection_.get();
    connection.pump();
    if (connection.ready() && notches != 0) {
        // libei's y grows towards the player.
        ei_device_scroll_discrete(connection.device, 0, -notches * notchSteps);
        connection.pending = true;
    }
}

void EiInput::key(unsigned key, bool down) {
    Connection& connection = connection_.get();
    connection.pump();
    if (connection.ready()) {
        ei_device_keyboard_key(connection.device, key, down);
        connection.pending = true;
    }
}

void EiInput::flush() {
    connection_->frame();
}

} // namespace opensu::session
