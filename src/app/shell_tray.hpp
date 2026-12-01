// shell_tray — Painted Wall's icon in the desktop's tray, so it can run with its window put away
// and go on serving its library and remote play: closing the window hides it, and the menu shows or
// hides it and quits Painted Wall. SDL's tray: a StatusNotifierItem through libappindicator on
// Linux, the notification area on Windows, the menu bar on macOS.
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>

#include "shell_session.hpp"

struct SDL_Tray;
struct SDL_TrayEntry;
struct SDL_Surface;
struct SDL_Window;

namespace paintedwall::app {

class ShellTray {
  public:
    /// The tray with the icon drawn from `icon` (an SVG), putting away `window` through
    /// `session`; nothing where the session cannot hide the window or the desktop has no tray,
    /// which is logged. Made on the thread that pumps SDL's events, which calls the menu back.
    [[nodiscard]] static std::unique_ptr<ShellTray> open(const std::filesystem::path& icon,
                                                         ShellSession& session, SDL_Window* window);
    ~ShellTray();

    ShellTray(const ShellTray&) = delete;
    ShellTray& operator=(const ShellTray&) = delete;
    ShellTray(ShellTray&&) = delete;
    ShellTray& operator=(ShellTray&&) = delete;

    /// Hides the window when its close was asked and does what the menu asked since the last
    /// call: true when that was to quit Painted Wall.
    [[nodiscard]] bool service(bool windowClosed);

  private:
    enum class Ask : std::uint8_t { None, Toggle, Quit };

    ShellTray(SDL_Tray* tray, SDL_Surface* icon, ShellSession& session, SDL_Window* window);
    void hide(bool hidden);

    SDL_Tray* tray_;
    SDL_Surface* icon_;
    ShellSession& session_;
    SDL_Window* window_;
    SDL_TrayEntry* toggle_{nullptr};
    bool hidden_{false};
    Ask asked_{Ask::None};
};

} // namespace paintedwall::app
