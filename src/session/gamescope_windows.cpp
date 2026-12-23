#include "gamescope_windows.hpp"

#include <span>

#include <wayland-client.h>

#include "gamescope-windows-client-protocol.h"
#include "wayland_link.hpp"

namespace opensu::session {

struct GamescopeWindows::Connection {
    Connection(const std::string& name, std::string_view purpose)
        : stage{name, purpose, WaylandLink::Windows} {
        gamescope_windows_add_listener(stage.windows(), &listener, this);
        // The bind's own events: the list and the focus as they are.
        stage.roundtrip();
    }

    [[nodiscard]] bool lost() const noexcept {
        return stage.lost();
    }

    WaylandLink stage;
    std::vector<FocusableWindow> focusable;
    std::uint64_t focused{0};
    std::pair<std::uint32_t, std::uint32_t> size;
    bool cursorEmpty{false};
    bool changed{true};

  private:
    static void onFocusable(void* data, gamescope_windows* /*windows*/, wl_array* list) {
        auto* self = static_cast<Connection*>(data);
        const std::span<const std::uint32_t> values{static_cast<const std::uint32_t*>(list->data),
                                                    list->size / sizeof(std::uint32_t)};
        self->focusable = parseFocusable(values);
        self->changed = true;
    }

    static void onFocused(void* data, gamescope_windows* /*windows*/, std::uint32_t window) {
        auto* self = static_cast<Connection*>(data);
        self->focused = window;
        self->changed = true;
    }

    static void onFocusedSize(void* data, gamescope_windows* /*windows*/, std::uint32_t width,
                              std::uint32_t height) {
        static_cast<Connection*>(data)->size = {width, height};
    }

    static void onCursorEmpty(void* data, gamescope_windows* /*windows*/, std::uint32_t empty) {
        static_cast<Connection*>(data)->cursorEmpty = empty != 0;
    }

    static constexpr gamescope_windows_listener listener{.focusable = onFocusable,
                                                         .focused = onFocused,
                                                         .focused_size = onFocusedSize,
                                                         .cursor_empty = onCursorEmpty};
};

GamescopeWindows::GamescopeWindows(const display::GameDisplaySource& display)
    : connection_{display, &display::GameDisplay::waylandDisplay, "to watch Gamescope's windows"} {
}

GamescopeWindows::~GamescopeWindows() = default;

const std::vector<FocusableWindow>& GamescopeWindows::focusable() {
    Connection& connection = connection_.get();
    connection.stage.dispatch();
    return connection.focusable;
}

std::uint64_t GamescopeWindows::focused() {
    Connection& connection = connection_.get();
    connection.stage.dispatch();
    return connection.focused;
}

bool GamescopeWindows::anyOwnedBy(const std::vector<launch::ProcessId>& pids) {
    return !ownedBy(focusable(), pids).empty();
}

std::pair<std::uint32_t, std::uint32_t> GamescopeWindows::focusedSize() {
    Connection& connection = connection_.get();
    connection.stage.dispatch();
    return connection.size;
}

bool GamescopeWindows::cursorEmpty() {
    Connection& connection = connection_.get();
    connection.stage.dispatch();
    return connection.cursorEmpty;
}

std::optional<display::FocusedWindow> GamescopeWindows::takeChange() {
    Connection& connection = connection_.get();
    connection.stage.dispatch();
    if (reported_ && !connection.changed) {
        return std::nullopt;
    }
    reported_ = true;
    connection.changed = false;
    return describeFocus(connection.focused, connection.focusable);
}

} // namespace opensu::session
