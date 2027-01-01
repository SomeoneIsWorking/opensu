#include "gamescope.hpp"

#include <string_view>
#include <system_error>

#include "lucent/log.h"

namespace opensu::session {
namespace {

/// Gamescope's children get its own socket as WAYLAND_DISPLAY, so a Wayland game shows inside it.
constexpr std::string_view exposeWayland = "--expose-wayland";
/// openSU's window is the size of the screen the picture is on now, a TV plugged in later included.
constexpr std::string_view screenFollowsOutput = "--screen-follows-output";
/// Touches reach openSU's window as touches. As Gamescope's own clicks they lose their place while
/// the window holds the pointer for a game.
constexpr std::string_view touchMode = "--default-touch-mode";
constexpr std::string_view touchPassthrough = "4";

} // namespace

std::vector<std::string> gamescopeArgs(const std::string& program,
                                       const std::vector<std::string>& args) {
    std::vector<std::string> top{"--backend",
                                 "drm",
                                 std::string{exposeWayland},
                                 std::string{screenFollowsOutput},
                                 std::string{touchMode},
                                 std::string{touchPassthrough},
                                 "--",
                                 program};
    top.insert(top.end(), args.begin(), args.end());
    return top;
}

std::filesystem::path ownExecutable() {
    std::error_code ec;
    std::filesystem::path self = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (ec) {
        lucent::error("session", "cannot find this executable: {}", ec.message());
        return {};
    }
    return self;
}

} // namespace opensu::session
