#include "gamescope_windows.hpp"

#include <algorithm>
#include <span>

#include <wayland-client.h>

#include "gamescope-windows-client-protocol.h"
#include "stage_wayland.hpp"

namespace paintedwall::session {

struct GamescopeWindows::Connection {
    Connection(const std::string& name, std::string_view purpose)
        : stage{name, purpose, StageWayland::Windows} {
        gamescope_windows_add_listener(stage.windows(), &listener, this);
        // The bind's own events: the list and the focus as they are.
        stage.roundtrip();
    }

    [[nodiscard]] bool lost() const noexcept {
        return stage.lost();
    }

    StageWayland stage;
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

GamescopeWindows::GamescopeWindows(const std::string& display)
    : connection_{display, "to watch Gamescope's windows"} {
}

GamescopeWindows::~GamescopeWindows() = default;

std::vector<launch::ProcessId> GamescopeWindows::owners() {
    Connection& connection = connection_.get();
    connection.stage.dispatch();
    std::vector<launch::ProcessId> pids;
    pids.reserve(connection.focusable.size());
    for (const FocusableWindow& window : connection.focusable) {
        pids.push_back(window.pid);
    }
    return pids;
}

std::optional<std::uint64_t> GamescopeWindows::xWindowOwnedBy(
    const std::vector<launch::ProcessId>& pids) {
    Connection& connection = connection_.get();
    connection.stage.dispatch();
    for (const FocusableWindow& window : connection.focusable) {
        if ((window.window & xdgWindowBit) == 0 && std::ranges::find(pids, window.pid) != pids.end()) {
            return window.window;
        }
    }
    return std::nullopt;
}

bool GamescopeWindows::anyOwnedBy(const std::vector<launch::ProcessId>& pids) {
    return std::ranges::any_of(owners(), [&pids](launch::ProcessId owner) {
        return std::ranges::find(pids, owner) != pids.end();
    });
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

} // namespace paintedwall::session
