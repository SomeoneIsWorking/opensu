// remote_key — what a key means on a TV remote, which a keyboard on the same television shares some
// of.
#pragma once

#include <cstdint>

#include <SDL3/SDL_scancode.h>

namespace opensu::app {

enum class RemoteKey : std::uint8_t {
    Ok,
    Menu,
    /// The arrows and Back, which a keyboard has as well.
    Shared,
    /// A keyboard's alone.
    None,
};

/// Android's AKEYCODE_DPAD_CENTER, which SDL makes the Return key of and leaves in `raw`.
inline constexpr std::uint16_t androidDpadCentre = 23;

/// The key of an SDL event with `scancode` and the system's own `raw` code, Android's where
/// `android`.
[[nodiscard]] constexpr RemoteKey remoteKeyOf(SDL_Scancode scancode, std::uint16_t raw,
                                              bool android) noexcept {
    if (android && raw == androidDpadCentre) {
        return RemoteKey::Ok;
    }
    switch (scancode) {
    case SDL_SCANCODE_SELECT:
        return RemoteKey::Ok;
    case SDL_SCANCODE_MENU:
        return RemoteKey::Menu;
    case SDL_SCANCODE_UP:
    case SDL_SCANCODE_DOWN:
    case SDL_SCANCODE_LEFT:
    case SDL_SCANCODE_RIGHT:
    case SDL_SCANCODE_AC_BACK:
        return RemoteKey::Shared;
    default:
        return RemoteKey::None;
    }
}

} // namespace opensu::app
