// launch — the environment a program openSU starts gets: openSU's own, less what was
// meant for openSU's process alone, with an AppImage's own updater kept from asking.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace opensu::launch {

/// Turns the Gamescope WSI Vulkan layer off. Set for the shell inside Gamescope, whose window
/// must reach Gamescope through Xwayland on its 32-bit visual: the layer gives it a Wayland
/// swapchain, which SDL makes opaque. Games keep the layer, so no child is given it.
inline constexpr std::string_view gamescopeWsiOff = "DISABLE_GAMESCOPE_WSI";

/// What a launcher that starts openSU (RecompLauncher, Quiver) tells it with, each name starting
/// so. A game given them would turn its own updater off and write in openSU's folder.
inline constexpr std::string_view launcherVariables = "RECOMPLAUNCHER";

/// Whether variable `name`, upper-cased where the system ignores case, was meant for openSU's
/// process alone.
[[nodiscard]] constexpr bool forOpenSuAlone(std::string_view name) noexcept {
    return name == gamescopeWsiOff || name == launcherVariables ||
           (name.starts_with(launcherVariables) && name[launcherVariables.size()] == '_');
}

/// Keeps the self-updater that pkgforge's AppImages run at start (`bin/10-self-updater.hook`) from
/// asking to update before the program opens; openSU offers the updates itself.
inline constexpr std::string_view appImageUpdatesOff = "DISABLE_AUTO_UPDATES=1";

/// The `envp` for exec, built in the parent before a fork (allocating in a forked child of a
/// threaded process is not safe), owning the strings the pointers refer to.
class ChildEnvironment {
  public:
    /// openSU's own environment with each "NAME=value" of `added` set over it.
    explicit ChildEnvironment(const std::vector<std::string>& added = {});

    [[nodiscard]] char** data() noexcept {
        return pointers_.data();
    }

  private:
    std::vector<std::string> owned_;
    std::vector<char*> pointers_;
};

} // namespace opensu::launch
