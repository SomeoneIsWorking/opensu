// window_focus — Gamescope's focus properties read as `display::FocusedWindow`.
//
// Gamescope names the focused window in GAMESCOPE_FOCUSED_WINDOW on the root and lists each window
// it could focus in GAMESCOPE_FOCUSABLE_WINDOWS as (window, app id, pid) triples. Outside Steam
// mode (`-e`, which openSU does not pass) a window's app id is its own window id, except one
// that carries STEAM_BIGPICTURE, whose app id is Steam's, 769 (steamcompmgr.cpp:5825-5839,
// 6930-6939).
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "display/focus.hpp"
#include "launch/process_id.hpp"

namespace opensu::session {

/// One entry of GAMESCOPE_FOCUSABLE_WINDOWS.
struct FocusableWindow {
    std::uint64_t window{};
    std::uint32_t appId{};
    launch::ProcessId pid{};

    bool operator==(const FocusableWindow&) const = default;
};

/// The bit the fork sets on an xdg window's id, which names no X window.
inline constexpr std::uint64_t xdgWindowBit = 0x80000000U;

/// Whether Gamescope's `window` is an xdg (Wayland) one, which X requests cannot name.
[[nodiscard]] constexpr bool isXdgWindow(std::uint64_t window) noexcept {
    return (window & xdgWindowBit) != 0;
}

/// The (window, app id, pid) triples of gamescope_windows' focusable list; a trailing partial
/// triple is dropped.
[[nodiscard]] std::vector<FocusableWindow> parseFocusable(std::span<const std::uint32_t> values);

/// Those of `windows` one of `pids` owns, in their order.
[[nodiscard]] std::vector<FocusableWindow> ownedBy(const std::vector<FocusableWindow>& windows,
                                                   const std::vector<launch::ProcessId>& pids);

/// `window` with its app id and pid from `focusable`.
[[nodiscard]] display::FocusedWindow describeFocus(std::uint64_t window,
                                                   const std::vector<FocusableWindow>& focusable);

} // namespace opensu::session
