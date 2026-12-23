// window_titles — the title of an X window on a Gamescope's Xwayland, read from the window itself:
// gamescope_windows sends ids, app ids and pids only. An xdg window has no X id to ask by, and the
// fork does not send its title, so it reads as untitled.
#pragma once

#include <cstdint>
#include <string>

#include "reconnecting.hpp"

namespace opensu::session {

class WindowTitles {
  public:
    /// Connects to the Xwayland of `display`, and again after the stage restarts. Throws
    /// std::runtime_error when it cannot be opened.
    explicit WindowTitles(const display::GameDisplaySource& display);
    ~WindowTitles();

    WindowTitles(const WindowTitles&) = delete;
    WindowTitles& operator=(const WindowTitles&) = delete;
    WindowTitles(WindowTitles&&) = delete;
    WindowTitles& operator=(WindowTitles&&) = delete;

    /// `window`'s title in UTF-8 (_NET_WM_NAME, else WM_NAME); empty when it has none, it closed,
    /// or it is an xdg window.
    [[nodiscard]] std::string of(std::uint64_t window);

  private:
    struct Connection;
    Reconnecting<Connection> connection_;
};

} // namespace opensu::session
