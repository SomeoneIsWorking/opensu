#include "game_window.hpp"

#include <span>
#include <stdexcept>

// Last: Xlib defines None, Bool and the like as macros.
#include <X11/Xlib.h>
#include <X11/extensions/Xfixes.h>

namespace paintedwall::stream {
namespace {

/// An ARGB pixel's alpha.
constexpr unsigned long alphaMask = 0xff000000UL;

} // namespace

struct GameWindow::Connection {
    Display* display{};
    int fixesEvent{};
    bool hidden{false};

    void read() {
        XFixesCursorImage* image = XFixesGetCursorImage(display);
        if (image == nullptr) {
            return;
        }
        const std::span<const unsigned long> pixels{
            image->pixels, static_cast<std::size_t>(image->width) * image->height};
        hidden = true;
        for (const unsigned long pixel : pixels) {
            if ((pixel & alphaMask) != 0) {
                hidden = false;
                break;
            }
        }
        XFree(image);
    }
};

GameWindow::GameWindow(const std::string& x11Display)
    : connection_{std::make_unique<Connection>()} {
    connection_->display = XOpenDisplay(x11Display.c_str());
    if (connection_->display == nullptr) {
        throw std::runtime_error{"cannot open the X display " + x11Display};
    }
    int error = 0;
    if (XFixesQueryExtension(connection_->display, &connection_->fixesEvent, &error) == False) {
        XCloseDisplay(connection_->display);
        throw std::runtime_error{"the X display " + x11Display + " has no XFixes"};
    }
    XFixesSelectCursorInput(connection_->display, DefaultRootWindow(connection_->display),
                            XFixesDisplayCursorNotifyMask);
    connection_->read();
}

GameWindow::~GameWindow() {
    XCloseDisplay(connection_->display);
}

bool GameWindow::hidesCursor() {
    bool changed = false;
    while (XPending(connection_->display) > 0) {
        XEvent event;
        XNextEvent(connection_->display, &event);
        changed = changed || event.type == connection_->fixesEvent + XFixesCursorNotify;
    }
    if (changed) {
        connection_->read();
    }
    return connection_->hidden;
}

} // namespace paintedwall::stream
