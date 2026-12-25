#include "stage_text.hpp"

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string_view>

#include "gamescope-input-method-client-protocol.h"
#include "wayland_link.hpp"

namespace opensu::session {

struct StageText::Connection {
    Connection(const std::string& name, std::string_view purpose)
        : stage{name, purpose, WaylandLink::Seat | WaylandLink::InputMethod},
          method{
              gamescope_input_method_manager_create_input_method(stage.inputMethod(), stage.seat())} {
        gamescope_input_method_add_listener(method, &listener, this);
        stage.roundtrip();
        if (!serial) {
            gamescope_input_method_destroy(method);
            throw std::runtime_error{"the Wayland display " + name + " takes no input method"};
        }
    }

    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    Connection(Connection&&) = delete;
    Connection& operator=(Connection&&) = delete;

    ~Connection() {
        gamescope_input_method_destroy(method);
    }

    [[nodiscard]] bool lost() const noexcept {
        return stage.lost();
    }

    WaylandLink stage;
    gamescope_input_method* method;
    /// What a commit must carry; none while the stage does not take this input method.
    std::optional<std::uint32_t> serial;

  private:
    static void onUnavailable(void* data, gamescope_input_method* /*method*/) {
        static_cast<Connection*>(data)->serial.reset();
    }
    static void onDone(void* data, gamescope_input_method* /*method*/, std::uint32_t serial) {
        static_cast<Connection*>(data)->serial = serial;
    }

    static constexpr gamescope_input_method_listener listener{.unavailable = onUnavailable,
                                                              .done = onDone};
};

StageText::StageText(const display::GameDisplaySource& display)
    : connection_{display, &display::GameDisplay::waylandDisplay, "to type into it"} {
}

StageText::~StageText() = default;

bool StageText::type(const std::string& text) {
    Connection& connection = connection_.get();
    connection.stage.dispatch();
    if (connection.lost() || !connection.serial) {
        return false;
    }
    gamescope_input_method_set_string(connection.method, text.c_str());
    gamescope_input_method_commit(connection.method, *connection.serial);
    connection.stage.dispatch();
    return !connection.lost();
}

} // namespace opensu::session
