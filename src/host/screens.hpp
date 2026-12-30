// screens — the screens connected to the machine and the one openSU is shown on, through the
// desktop's display settings (KScreen's `kscreen-doctor` on KDE, which reaches KWin over D-Bus from
// inside openSU's Gamescope too). Using a screen turns it on in the mode the desktop last
// gave it and makes it the main one, and turns every other screen off. In openSU's own session its
// Gamescope shows one screen, a TV before the built-in one until the built-in one is picked.
// Another desktop has none to choose.
#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "runner.hpp"
#include "screen_mode.hpp"

namespace opensu::host {

struct Screen {
    /// The connector, as the desktop names it (`eDP-1`, `DP-2`, `HDMI-A-1`).
    std::string id;
    /// As the player reads it: "Built-in screen", or the connection and its connector.
    std::string name;
    /// Its mode, "1920x1080 at 60 Hz", or in openSU's own session "Up to 3840x2160"; empty when the
    /// desktop gives none.
    std::string mode;
    /// Whether openSU is shown on it: on, and the main screen among those on.
    bool inUse{false};
    /// The machine's own panel.
    bool builtIn{false};

    bool operator==(const Screen&) const = default;
};

/// Whether the DRM `connector` is a machine's own panel.
[[nodiscard]] bool builtInConnector(std::string_view connector);

/// The connected screens in `kscreenJson` (`kscreen-doctor -j`), the built-in one first; nothing
/// when it is no such answer.
[[nodiscard]] std::optional<std::vector<Screen>> screensOf(std::string_view kscreenJson);

class Screens {
  public:
    virtual ~Screens() = default;

    /// The connected screens now, or nothing when the desktop's display settings cannot be read.
    [[nodiscard]] virtual std::optional<std::vector<Screen>> read() = 0;
    /// Shows openSU on screen `id` alone; empty when done, else why not.
    virtual std::string use(const std::string& id) = 0;
    /// The modes openSU can give the screen it is on; empty where the desktop keeps the mode.
    [[nodiscard]] virtual std::vector<ScreenMode> modes() {
        return {};
    }
    /// Drives the screen openSU is on at `mode`, or with none at the one it starts with; empty when
    /// asked, else why not.
    virtual std::string setMode(const std::optional<ScreenMode>& /*mode*/) {
        return "the desktop keeps the resolution";
    }
};

/// Shows openSU on the connected screen after the one it is on, so with two it goes back and forth;
/// empty when done, else why not. `screens` may be null.
[[nodiscard]] std::string useNextScreen(Screens* screens);

/// The screens through `kscreen-doctor` on the desktop's Wayland socket `desktopWayland`; none
/// when it is empty.
[[nodiscard]] std::unique_ptr<Screens> makeKScreenScreens(Runner run, std::string desktopWayland);

/// What openSU's own session's Gamescope is asked.
struct SessionOutput {
    /// Has it show the built-in screen over a TV, or the TV again.
    std::function<void(bool builtIn)> forceBuiltIn;
    /// Has it drive the screen it shows at `mode`, or at its own with none.
    std::function<void(const std::optional<ScreenMode>& mode)> setMode;
    /// The modes of the screen on a connector's folder.
    std::function<std::vector<ScreenMode>(const std::filesystem::path& connector)> modes;
};

/// The screens of openSU's own session, whose Gamescope drives them: the connectors under `drm`
/// (`/sys/class/drm`).
[[nodiscard]] std::unique_ptr<Screens> makeSessionScreens(std::filesystem::path drm,
                                                          SessionOutput output);

/// Wraps `inner` so reads pass and changes are refused with `reason`; for hidden runs.
[[nodiscard]] std::unique_ptr<Screens> makeReadOnlyScreens(std::unique_ptr<Screens> inner,
                                                           std::string reason);

} // namespace opensu::host
