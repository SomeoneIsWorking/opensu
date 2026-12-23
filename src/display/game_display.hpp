// game_display — where games show and are driven: the Gamescope they run in, openSU's own or
// its stage (`session::GameStage`).
#pragma once

#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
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
    /// Which start of its Gamescope this is: window ids and what it was told end with one.
    unsigned run{0};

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

/// Why what needs the display cannot have it while it is away.
inline constexpr std::string_view displayAway = "the stage games run on is not up";

/// Where games show now, asked at each use: a stage that restarts can come back under other names,
/// so whoever opens a connection or starts a program keeps this, never a `GameDisplay`. Copies ask
/// the same owner, which outlives them. Any thread.
class GameDisplaySource {
  public:
    using Ask = std::function<std::optional<GameDisplay>()>;

    /// openSU's own display, which a program it starts has already: no names.
    GameDisplaySource() : GameDisplaySource{fixed({})} {
    }
    /// The display `ask` names, nothing while it is away.
    explicit GameDisplaySource(Ask ask) : ask_{std::move(ask)} {
    }
    /// A display that keeps its names for this process's life: the Gamescope openSU runs in.
    [[nodiscard]] static GameDisplaySource fixed(GameDisplay display) {
        return GameDisplaySource{[display = std::move(display)] {
            return std::optional{display};
        }};
    }

    /// Its names now; nothing while it is away.
    [[nodiscard]] std::optional<GameDisplay> now() const {
        return ask_();
    }
    /// Its names now; throws std::runtime_error while it is away.
    [[nodiscard]] GameDisplay require() const {
        std::optional<GameDisplay> display = now();
        if (!display) {
            throw std::runtime_error{std::string{displayAway}};
        }
        return *std::move(display);
    }

  private:
    Ask ask_;
};

} // namespace opensu::display
