#include "gamescope_overlay.hpp"

#include <stdexcept>

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/shape.h>

#include "lucent/log.h"

namespace paintedwall::session {

struct GamescopeOverlay::Connection {
    Display* display{};
    Window window{};
    Atom overlay{};
    Atom opacity{};
    Atom inputFocus{};
    Atom edgeTouch{};

    /// A CARDINAL property value.
    struct Cardinal {
        unsigned long value;
    };

    void set(Atom property, Cardinal cardinal) const {
        // Format-32 property data is an array of long, whatever its width.
        const long data = static_cast<long>(cardinal.value);
        XChangeProperty(display, window, property, XA_CARDINAL, 32, PropModeReplace,
                        reinterpret_cast<const unsigned char*>(&data), 1);
    }
    void remove(Atom property) const {
        XDeleteProperty(display, window, property);
    }
    void flush() const {
        XFlush(display);
    }
};

namespace {

// _NET_WM_WINDOW_OPACITY: 0 is transparent, 0xffffffff opaque.
constexpr unsigned long opaque = 0xffffffffUL;

} // namespace

GamescopeOverlay::GamescopeOverlay(std::uint64_t window)
    : connection_{std::make_unique<Connection>()} {
    connection_->display = XOpenDisplay(nullptr);
    if (connection_->display == nullptr) {
        throw std::runtime_error{"cannot open the X display for the Gamescope overlay"};
    }
    connection_->window = static_cast<Window>(window);
    connection_->overlay = XInternAtom(connection_->display, "STEAM_OVERLAY", False);
    connection_->opacity = XInternAtom(connection_->display, "_NET_WM_WINDOW_OPACITY", False);
    connection_->inputFocus = XInternAtom(connection_->display, "STEAM_INPUT_FOCUS", False);
    connection_->edgeTouch = XInternAtom(connection_->display, "GAMESCOPE_EDGE_TOUCH_LEFT", False);
    XWindowAttributes attributes{};
    XGetWindowAttributes(connection_->display, connection_->window, &attributes);
    // Gamescope treats a 24-bit window as opaque (rendervulkan.cpp:2556-2575).
    if (attributes.depth != 32) {
        lucent::error("session", "window depth is {}, not 32: the overlay will hide the game",
                      attributes.depth);
    }
    lucent::info("session", "overlay window 0x{:x}, depth {}, {}x{}", connection_->window,
                 attributes.depth, attributes.width, attributes.height);
}

GamescopeOverlay::~GamescopeOverlay() {
    XCloseDisplay(connection_->display);
}

void GamescopeOverlay::enter() {
    game_ = true;
    mode_ = display::OverlayMode::Hidden;
    ordinary();
}

void GamescopeOverlay::show(display::OverlayMode mode) {
    mode_ = mode;
    if (mode == display::OverlayMode::Hidden) {
        ordinary();
        return;
    }
    connection_->set(connection_->opacity, {opaque});
    connection_->set(connection_->overlay, {1});
    connection_->set(connection_->inputFocus,
                     {mode == display::OverlayMode::Interactive ? 1UL : 0UL});
    shapeInput();
    connection_->flush();
}

void GamescopeOverlay::leave() {
    game_ = false;
    ordinary();
}

void GamescopeOverlay::touchEdge(int pixels) {
    if (pixels == edge_) {
        return;
    }
    edge_ = pixels;
    connection_->set(connection_->edgeTouch, {static_cast<unsigned long>(pixels)});
    shapeInput();
    connection_->flush();
}

void GamescopeOverlay::shapeInput() {
    // X gives a press to the window on top, which this one is while a game runs.
    if (!game_ || mode_ == display::OverlayMode::Interactive || edge_ == 0) {
        XFixesSetWindowShapeRegion(connection_->display, connection_->window, ShapeInput, 0, 0,
                                   None);
        return;
    }
    XRectangle band{0, 0, static_cast<unsigned short>(edge_), 0x7fff};
    const XserverRegion region = XFixesCreateRegion(connection_->display, &band, 1);
    XFixesSetWindowShapeRegion(connection_->display, connection_->window, ShapeInput, 0, 0, region);
    XFixesDestroyRegion(connection_->display, region);
}

void GamescopeOverlay::ordinary() {
    shapeInput();
    connection_->remove(connection_->overlay);
    connection_->remove(connection_->inputFocus);
    connection_->remove(connection_->opacity);
    connection_->flush();
}

} // namespace paintedwall::session
