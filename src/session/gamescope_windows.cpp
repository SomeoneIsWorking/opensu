#include "gamescope_windows.hpp"

#include <algorithm>
#include <map>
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
    std::map<std::uint64_t, std::string> titles;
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
        // A window that joins the list has its title sent first.
        std::erase_if(self->titles, [self](const auto& titled) {
            return std::ranges::find(self->focusable, titled.first, &FocusableWindow::window) ==
                   self->focusable.end();
        });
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

    static void onTitle(void* data, gamescope_windows* /*windows*/, std::uint32_t window,
                        const char* title) {
        static_cast<Connection*>(data)->titles.insert_or_assign(window, title);
    }

    static constexpr gamescope_windows_listener listener{.focusable = onFocusable,
                                                         .focused = onFocused,
                                                         .focused_size = onFocusedSize,
                                                         .cursor_empty = onCursorEmpty,
                                                         .title = onTitle};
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

std::string GamescopeWindows::titleOf(std::uint64_t window) {
    Connection& connection = connection_.get();
    connection.stage.dispatch();
    const auto title = connection.titles.find(window);
    return title == connection.titles.end() ? std::string{} : title->second;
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
