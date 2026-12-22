#pragma once

namespace opensu::app {

/// The command that opens a URL in the player's default browser: `open` on macOS, `xdg-open`
/// elsewhere (it resolves the default browser, Flatpak ones included, as the desktop does). Empty
/// where no command opens one (Android): nothing that leads to a page is offered then.
#ifdef __ANDROID__
inline constexpr const char* defaultBrowser = "";
#elif defined(__APPLE__)
inline constexpr const char* defaultBrowser = "open";
#else
inline constexpr const char* defaultBrowser = "xdg-open";
#endif

} // namespace opensu::app
