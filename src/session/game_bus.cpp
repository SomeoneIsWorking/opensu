#include "game_bus.hpp"

namespace opensu::session {

GameBus::GameBus(const Options& options)
    : socket_{options.socket},
      kept_{{.name = "the games' session bus",
             .program = options.proxy,
             .arguments = {options.desktopBus, options.socket.string(),
                           "--route=org.freedesktop.portal.Desktop=" + options.files +
                               "@org.freedesktop.portal.FileChooser"},
             .environment = {},
             .group = options.group,
             .containment = options.containment,
             .output = options.output}} {
}

std::string GameBus::address() const {
    return kept_.running() ? "unix:path=" + socket_.string() : std::string{};
}

} // namespace opensu::session
