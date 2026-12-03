// game_display — where games show and are driven: the Gamescope they run in, Painted Wall's own or
// its stage (`session::GameStage`).
#pragma once

#include <string>
#include <vector>

namespace paintedwall::display {

struct GameDisplay {
    /// Its Xwayland (DISPLAY).
    std::string x11Display;
    /// Its Wayland socket under XDG_RUNTIME_DIR (GAMESCOPE_WAYLAND_DISPLAY, also WAYLAND_DISPLAY).
    std::string waylandDisplay;
    /// Its libei socket (LIBEI_SOCKET).
    std::string eiSocket;

    bool operator==(const GameDisplay&) const = default;

    /// The "NAME=value"s a program started on it gets over Painted Wall's own environment.
    [[nodiscard]] std::vector<std::string> environment() const {
        std::vector<std::string> set;
        if (!x11Display.empty()) {
            set.push_back("DISPLAY=" + x11Display);
        }
        if (!waylandDisplay.empty()) {
            set.push_back("WAYLAND_DISPLAY=" + waylandDisplay);
            set.push_back("GAMESCOPE_WAYLAND_DISPLAY=" + waylandDisplay);
        }
        if (!eiSocket.empty()) {
            set.push_back("LIBEI_SOCKET=" + eiSocket);
        }
        return set;
    }
};

} // namespace paintedwall::display
