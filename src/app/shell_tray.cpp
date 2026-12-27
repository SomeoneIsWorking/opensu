#include "shell_tray.hpp"

#include <optional>
#include <utility>
#include <vector>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_tray.h>

#include "lucent/log.h"
#include "svg/svg_raster.hpp"

namespace opensu::app {
namespace {

constexpr int iconPixels = 64;
constexpr const char* tooltip = OPENSU_DISPLAY_NAME;
constexpr const char* showLabel = "Show " OPENSU_DISPLAY_NAME;
constexpr const char* hideLabel = "Hide " OPENSU_DISPLAY_NAME;

} // namespace

std::unique_ptr<ShellTray> ShellTray::open(const std::filesystem::path& icon, ShellSession& session,
                                           SDL_Window* window) {
    std::optional<std::vector<unsigned char>> pixels = svg::rasterise(icon, iconPixels, iconPixels);
    if (!pixels) {
        lucent::warn("tray", "no tray: " OPENSU_DISPLAY_NAME "'s icon {} cannot be read",
                     icon.string());
        return nullptr;
    }
    // A surface made over the pixels only borrows them, so the icon kept is a copy that owns its
    // own.
    SDL_Surface* surface = SDL_CreateSurfaceFrom(iconPixels, iconPixels, SDL_PIXELFORMAT_RGBA32,
                                                 pixels->data(), iconPixels * 4);
    if (surface == nullptr) {
        lucent::warn("tray", "no tray: the icon's surface: {}", SDL_GetError());
        return nullptr;
    }
    SDL_Surface* owned = SDL_DuplicateSurface(surface);
    SDL_DestroySurface(surface);
    if (owned == nullptr) {
        lucent::warn("tray", "no tray: the icon's surface: {}", SDL_GetError());
        return nullptr;
    }
    SDL_Tray* tray = SDL_CreateTray(owned, tooltip);
    if (tray == nullptr) {
        lucent::warn("tray", "no tray on this desktop: {}", SDL_GetError());
        SDL_DestroySurface(owned);
        return nullptr;
    }
    std::unique_ptr<ShellTray> made{new ShellTray{tray, owned, session, window}};
    lucent::info("tray", OPENSU_DISPLAY_NAME "'s icon is in the tray");
    return made;
}

ShellTray::ShellTray(SDL_Tray* tray, SDL_Surface* icon, ShellSession& session, SDL_Window* window)
    : tray_{tray}, icon_{icon}, session_{session}, window_{window} {
    SDL_TrayMenu* menu = SDL_CreateTrayMenu(tray_);
    toggle_ = SDL_InsertTrayEntryAt(menu, -1, hideLabel, SDL_TRAYENTRY_BUTTON);
    SDL_SetTrayEntryCallback(
        toggle_,
        [](void* self, SDL_TrayEntry* /*entry*/) {
            static_cast<ShellTray*>(self)->asked_ = Ask::Toggle;
        },
        this);
    SDL_TrayEntry* quit =
        SDL_InsertTrayEntryAt(menu, -1, "Quit " OPENSU_DISPLAY_NAME, SDL_TRAYENTRY_BUTTON);
    SDL_SetTrayEntryCallback(
        quit,
        [](void* self, SDL_TrayEntry* /*entry*/) {
            static_cast<ShellTray*>(self)->asked_ = Ask::Quit;
        },
        this);
}

ShellTray::~ShellTray() {
    SDL_DestroyTray(tray_);
    SDL_DestroySurface(icon_);
}

bool ShellTray::service(bool windowClosed) {
    if (windowClosed && !hidden_) {
        hide(true);
    }
    switch (std::exchange(asked_, Ask::None)) {
    case Ask::Toggle:
        hide(!hidden_);
        return false;
    case Ask::Quit:
        lucent::info("tray", "Quit " OPENSU_DISPLAY_NAME " from the tray");
        return true;
    case Ask::None:
        return false;
    }
    return false;
}

void ShellTray::showWindow() {
    if (hidden_) {
        hide(false);
    }
}

void ShellTray::hide(bool hidden) {
    hidden_ = hidden;
    session_.hideWindow(window_, hidden);
    SDL_SetTrayEntryLabel(toggle_, hidden ? showLabel : hideLabel);
    lucent::info("tray", OPENSU_DISPLAY_NAME "'s window {}",
                 hidden ? "put away in the tray" : "shown again");
}

} // namespace opensu::app
