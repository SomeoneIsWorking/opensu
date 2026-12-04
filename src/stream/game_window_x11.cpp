#include "game_window.hpp"

#include <span>
#include <stdexcept>

#include "lucent/log.h"
#include "window_focus.hpp"
#include "x_display.hpp"

// Last: Xlib defines None, Bool and the like as macros.
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/extensions/Xfixes.h>

namespace paintedwall::stream {
namespace {

/// An ARGB pixel's alpha.
constexpr unsigned long alphaMask = 0xff000000UL;

} // namespace

struct GameWindow::Connection {
    Connection(const std::string& name, std::string_view purpose)
        : owner{name, purpose}, display{owner.get()} {
    }

    session::XDisplay owner;
    Display* display;
    int fixesEvent{};
    bool hidden{false};
    Atom focusedAtom{};
    Window focused{};
    PictureSize size;

    /// The window Gamescope focuses, watched for its own resizes; its size read again.
    void readFocus() {
        Atom type{};
        int format = 0;
        unsigned long count = 0;
        unsigned long after = 0;
        unsigned char* data = nullptr;
        Window window{};
        if (XGetWindowProperty(display, DefaultRootWindow(display), focusedAtom, 0, 1, False,
                               XA_CARDINAL, &type, &format, &count, &after, &data) == Success &&
            data != nullptr && format == 32 && count == 1) {
            window = static_cast<Window>(*reinterpret_cast<unsigned long*>(data));
        }
        if (data != nullptr) {
            XFree(data);
        }
        // An xdg window has no X window to watch or measure.
        if (window != 0 && session::isXdgWindow(window)) {
            window = 0;
        }
        if (window != focused) {
            focused = window;
            if (focused != 0) {
                XSelectInput(display, focused, StructureNotifyMask);
            }
        }
        readSize();
    }

    void readSize() {
        PictureSize now;
        XWindowAttributes attributes{};
        if (focused != 0 && XGetWindowAttributes(display, focused, &attributes) != 0) {
            now = PictureSize{.width = attributes.width, .height = attributes.height};
        }
        if (now == size) {
            return;
        }
        size = now;
        lucent::info("remote", "the game's window is {}x{}", now.width, now.height);
    }

    /// Takes the display's events: a new cursor image, a new focus or the focused window resized.
    void pump() {
        bool cursorChanged = false;
        bool focusChanged = false;
        bool resized = false;
        while (XPending(display) > 0) {
            XEvent event;
            XNextEvent(display, &event);
            cursorChanged = cursorChanged || event.type == fixesEvent + XFixesCursorNotify;
            focusChanged = focusChanged ||
                           (event.type == PropertyNotify && event.xproperty.atom == focusedAtom);
            resized =
                resized || (event.type == ConfigureNotify && event.xconfigure.window == focused);
        }
        if (cursorChanged) {
            read();
        }
        if (focusChanged) {
            readFocus();
        } else if (resized) {
            readSize();
        }
    }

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
    : connection_{std::make_unique<Connection>(x11Display, "to watch the game's window")} {
    int error = 0;
    if (XFixesQueryExtension(connection_->display, &connection_->fixesEvent, &error) == False) {
        throw std::runtime_error{"the X display " + x11Display + " has no XFixes"};
    }
    XFixesSelectCursorInput(connection_->display, DefaultRootWindow(connection_->display),
                            XFixesDisplayCursorNotifyMask);
    connection_->focusedAtom = XInternAtom(connection_->display, "GAMESCOPE_FOCUSED_WINDOW", False);
    // The focus is a root property, so a new one arrives as the root's property change.
    XSelectInput(connection_->display, DefaultRootWindow(connection_->display), PropertyChangeMask);
    connection_->read();
    connection_->readFocus();
}

GameWindow::~GameWindow() = default;

bool GameWindow::hidesCursor() {
    connection_->pump();
    return connection_->hidden;
}

PictureSize GameWindow::size() {
    connection_->pump();
    return connection_->size;
}

} // namespace paintedwall::stream
