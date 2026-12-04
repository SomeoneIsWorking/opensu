#include "xtest_input.hpp"

#include "x_display.hpp"

#include <stdexcept>

// Last: Xlib defines None, Button1 and the like as macros.
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/extensions/XTest.h>
#include <X11/keysym.h>

namespace paintedwall::session {

struct XTestInput::Connection {
    Connection(const std::string& name, std::string_view purpose)
        : owner{name, purpose}, display{owner.get()} {
        int event = 0;
        int error = 0;
        int major = 0;
        int minor = 0;
        if (XTestQueryExtension(display, &event, &error, &major, &minor) == False) {
            throw std::runtime_error{"the X display " + name + " has no XTest"};
        }
    }

    [[nodiscard]] bool lost() const noexcept {
        return owner.lost();
    }

    XDisplay owner;
    Display* display;

    void key(KeyCode code, bool down) const {
        XTestFakeKeyEvent(display, code, down ? True : False, CurrentTime);
    }
    /// Presses and lets go of `code`, holding Shift around it when `shifted`.
    void tap(KeyCode code, bool shifted) const {
        const KeyCode shift = XKeysymToKeycode(display, XK_Shift_L);
        if (shifted) {
            key(shift, true);
        }
        key(code, true);
        key(code, false);
        if (shifted) {
            key(shift, false);
        }
        XFlush(display);
    }
};

XTestInput::XTestInput(const std::string& name) : connection_{name, "to type into the game"} {
}

XTestInput::~XTestInput() = default;

void XTestInput::key(unsigned keycode, bool down) {
    Connection& connection = connection_.get();
    connection.key(static_cast<KeyCode>(keycode), down);
}

bool XTestInput::type(char character) {
    Connection& connection = connection_.get();
    // Printable ASCII's keysyms are its codes (X11/keysymdef.h, Latin 1).
    if (character < ' ' || character > '~') {
        return false;
    }
    const auto symbol = static_cast<KeySym>(static_cast<unsigned char>(character));
    Display* display = connection.display;
    const KeyCode code = XKeysymToKeycode(display, symbol);
    if (code == 0) {
        return false;
    }
    for (const unsigned level : {0U, 1U}) {
        if (XkbKeycodeToKeysym(display, code, 0, static_cast<int>(level)) == symbol) {
            connection.tap(code, level == 1);
            return true;
        }
    }
    return false;
}

bool XTestInput::tap(EditKey key) {
    Connection& connection = connection_.get();
    const KeySym symbol = key == EditKey::Backspace ? XK_BackSpace
                          : key == EditKey::Return  ? XK_Return
                          : key == EditKey::Left    ? XK_Left
                                                    : XK_Right;
    const KeyCode code = XKeysymToKeycode(connection.display, symbol);
    if (code == 0) {
        return false;
    }
    connection.tap(code, false);
    return true;
}

void XTestInput::flush() {
    Connection& connection = connection_.get();
    XFlush(connection.display);
}

} // namespace paintedwall::session
