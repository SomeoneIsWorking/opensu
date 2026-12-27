// window_away — openSU running with its window put away: while the device hosts games for others,
// closing the window hides it and openSU goes on serving them. The tray icon shows that and brings
// the window back, except where the system does so itself (the Dock on macOS); a device that hosts
// nothing has no icon, and its window's close ends openSU.
#pragma once

#include <filesystem>
#include <memory>

#include "shell_session.hpp"
#include "shell_tray.hpp"

struct SDL_Window;

namespace opensu::app {

class WindowAway {
  public:
    /// For `window` in `session`, both outliving this; the tray's icon is drawn from `icon`.
    WindowAway(std::filesystem::path icon, ShellSession& session, SDL_Window* window);

    /// Follows whether this device `hosts` and the window's own close: true when openSU is to end.
    /// Each turn of the loop, on the thread that pumps SDL's events.
    [[nodiscard]] bool service(bool windowClosed, bool hosts);

  private:
    void followHosting(bool hosts);

    std::filesystem::path icon_;
    ShellSession& session_;
    SDL_Window* window_;
    bool hosts_{false};
    std::unique_ptr<ShellTray> tray_;
};

} // namespace opensu::app
