#pragma once

namespace paintedwall::app {

/// The command that opens a URL in the player's default browser: `open` on macOS, `xdg-open`
/// elsewhere (it resolves the default browser, Flatpak ones included, as the desktop does).
#ifdef __APPLE__
inline constexpr const char* defaultBrowser = "open";
#else
inline constexpr const char* defaultBrowser = "xdg-open";
#endif

} // namespace paintedwall::app
