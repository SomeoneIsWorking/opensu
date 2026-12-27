#include "window_away.hpp"

#include <utility>

#include "lucent/log.h"

namespace opensu::app {

WindowAway::WindowAway(std::filesystem::path icon, ShellSession& session, SDL_Window* window)
    : icon_{std::move(icon)}, session_{session}, window_{window} {
}

bool WindowAway::service(bool windowClosed, bool hosts) {
    if (!session_.hidesWindow()) {
        return windowClosed;
    }
    followHosting(hosts);
    if (tray_) {
        return tray_->service(windowClosed);
    }
    if (windowClosed && hosts && session_.bringsWindowBack()) {
        lucent::info("shell", "the window is hidden while this device hosts games");
        session_.hideWindow(window_, true);
        return false;
    }
    return windowClosed;
}

void WindowAway::followHosting(bool hosts) {
    if (hosts == std::exchange(hosts_, hosts) || session_.bringsWindowBack()) {
        return;
    }
    if (hosts) {
        tray_ = ShellTray::open(icon_, session_, window_);
    } else if (tray_) {
        tray_->showWindow();
        tray_.reset();
    }
}

} // namespace opensu::app
