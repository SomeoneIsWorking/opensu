#include <algorithm>

#include "screens.hpp"

namespace opensu::host {

std::string useNextScreen(Screens* screens) {
    const std::optional<std::vector<Screen>> connected =
        screens != nullptr ? screens->read() : std::nullopt;
    if (!connected || connected->empty()) {
        return "openSU cannot switch the screen here.";
    }
    if (connected->size() == 1) {
        return "No other screen is connected.";
    }
    const auto shown = std::ranges::find(*connected, true, &Screen::inUse);
    const std::size_t next =
        shown == connected->end() ? 0 : static_cast<std::size_t>(shown - connected->begin()) + 1;
    return screens->use((*connected)[next % connected->size()].id);
}

bool builtInConnector(std::string_view connector) {
    return connector.starts_with("eDP") || connector.starts_with("LVDS") ||
           connector.starts_with("DSI");
}

} // namespace opensu::host
