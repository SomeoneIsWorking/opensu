// game_display — where games show and are driven: the Gamescope they run in, openSU's own or
// its stage (`session::GameStage`).
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace opensu::display {

/// Qt programs in a Gamescope run through Xwayland, where a GL child window is part of its
/// window and fullscreen has no title bar; Wayland is for one built without X11.
inline constexpr std::string_view qtInGamescope = "QT_QPA_PLATFORM=xcb;wayland";

struct GameDisplay {
    /// Its Xwayland (DISPLAY).
    std::string x11Display;
    /// Its Wayland socket under XDG_RUNTIME_DIR (GAMESCOPE_WAYLAND_DISPLAY, also WAYLAND_DISPLAY).
    std::string waylandDisplay;
    /// Its libei socket (LIBEI_SOCKET).
    std::string eiSocket;

    bool operator==(const GameDisplay&) const = default;

    /// The "NAME=value"s a program started on it gets over openSU's own environment.
    [[nodiscard]] std::vector<std::string> environment() const {
        std::vector<std::string> set;
        if (!x11Display.empty()) {
            set.push_back("DISPLAY=" + x11Display);
        }
        if (!waylandDisplay.empty()) {
            set.emplace_back(qtInGamescope);
            set.push_back("WAYLAND_DISPLAY=" + waylandDisplay);
            set.push_back("GAMESCOPE_WAYLAND_DISPLAY=" + waylandDisplay);
        }
        if (!eiSocket.empty()) {
            set.push_back("LIBEI_SOCKET=" + eiSocket);
        }
        return set;
    }
};

} // namespace opensu::display
