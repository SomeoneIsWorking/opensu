#include "gamescope.hpp"

#include <string_view>
#include <system_error>

#include "lucent/log.h"

namespace paintedwall::session {
namespace {

/// Gamescope's children get its own socket as WAYLAND_DISPLAY, so a Wayland game shows inside it.
constexpr std::string_view exposeWayland = "--expose-wayland";

} // namespace

std::vector<std::string> gamescopeArgs(const std::string& program,
                                       const std::vector<std::string>& args) {
    std::vector<std::string> top{"--backend", "drm", std::string{exposeWayland}, "--", program};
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

} // namespace paintedwall::session
