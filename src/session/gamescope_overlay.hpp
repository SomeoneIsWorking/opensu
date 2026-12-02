// gamescope_overlay — draws Painted Wall's own window over a running game, as Steam's overlay does.
//
// Gamescope composites a window carrying STEAM_OVERLAY above the focused game, blended by
// _NET_WM_WINDOW_OPACITY and the window's own alpha; STEAM_INPUT_FOCUS hands it keyboard
// focus. All three are read on PropertyNotify, so they change while the window stays mapped.
// The window must be at least as wide as the root and have an ARGB visual
// (FLAG_WINDOW_TRANSPARENT). Gamescope 3.16.29, steamcompmgr.cpp:2689, 3300-3306, 4592-4621.
// It must be presented through Xwayland: the Gamescope WSI layer's Wayland swapchain is opaque
// for it, so CompositorSession turns the layer off for the shell.
// A full-width overlay is painted whenever it is not transparent; without STEAM_INPUT_FOCUS the
// game keeps the keyboard and the pointer (steamcompmgr.cpp:3340, 4632, 5247).
// An overlay is never focused, and a nested Gamescope with no focus unmaps its host window
// (steamcompmgr.cpp:5605, WaylandBackend.cpp:1063), so the window is the overlay only while it
// shows something; otherwise the game's newer windows outrank it (steamcompmgr.cpp:4237).
#pragma once

#include <cstdint>
#include <memory>

#include "display/overlay_mode.hpp"

namespace paintedwall::session {

class GamescopeOverlay {
  public:
    /// Opens a connection to the X display Painted Wall's window lives on. `window` is its X id.
    /// Throws std::runtime_error when the display cannot be opened.
    explicit GamescopeOverlay(std::uint64_t window);
    ~GamescopeOverlay();

    GamescopeOverlay(const GamescopeOverlay&) = delete;
    GamescopeOverlay& operator=(const GamescopeOverlay&) = delete;

    /// A game is running: the window stays an ordinary app, behind the game's windows.
    void enter();
    /// Shows the window over the game as the overlay, with the keyboard only when `Interactive`
    /// (`Typing` leaves the game the keyboard the on-screen keyboard types into);
    /// `Hidden` makes it an ordinary app again.
    void show(display::OverlayMode mode);
    /// The game's windows are gone: the window is an ordinary app and takes focus back.
    void leave();
    /// Touches that start within `pixels` of the left edge go to the window whatever has the
    /// focus (GAMESCOPE_EDGE_TOUCH_LEFT, Painted Wall's Gamescope fork), which keeps the window
    /// above the game; while the game has the input the window takes input only in that band.
    void touchEdge(int pixels);

  private:
    /// No overlay properties: a focus candidate Gamescope falls back to.
    void ordinary();
    /// The window's input shape: the edge band while a game has the input, else all of it.
    void shapeInput();

    struct Connection;
    std::unique_ptr<Connection> connection_;
    int edge_{0};
    bool game_{false};
    display::OverlayMode mode_{display::OverlayMode::Hidden};
};

} // namespace paintedwall::session
