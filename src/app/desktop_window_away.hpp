// desktop_window_away — how the desktop puts openSU's window away and who brings it back. One
// backend per OS, picked in CMakeLists.txt: SDL's hidden window on Windows, the hidden application
// on macOS, which its Dock icon shows again.
#pragma once

struct SDL_Window;

namespace opensu::app {

/// Whether the system itself shows the window again when the player asks, so no tray icon is
/// needed.
[[nodiscard]] bool desktopBringsWindowBack() noexcept;

/// Takes `window` off the desktop, or puts it back in front.
void putDesktopWindowAway(SDL_Window* window, bool away);

} // namespace opensu::app
