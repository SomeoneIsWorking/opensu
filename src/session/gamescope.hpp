// session — the top-level Gamescope command that wraps opensu itself in a login session.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace opensu::session {

/// The arguments of `gamescope --backend drm --expose-wayland --screen-follows-output
/// --default-touch-mode 4 -- program args...`: the DRM backend takes the connector's preferred
/// mode, and the X11 screen openSU is on takes that of another connector the picture moves to.
/// Touches are passed on as touches. With `--expose-wayland` Gamescope names its own socket in its
/// children's WAYLAND_DISPLAY (and XDG_SESSION_TYPE=wayland), where otherwise it leaves
/// WAYLAND_DISPLAY empty.
[[nodiscard]] std::vector<std::string> gamescopeArgs(const std::string& program,
                                                     const std::vector<std::string>& args);

/// This executable, which a Gamescope of openSU's runs; empty, with the reason logged, when
/// it cannot be found.
[[nodiscard]] std::filesystem::path ownExecutable();

} // namespace opensu::session
