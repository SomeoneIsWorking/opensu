#include "game_keys.hpp"

#include "x_display.hpp"

#include <array>
#include <map>
#include <stdexcept>

#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>
#include <X11/keysym.h>

namespace opensu::session {

struct GameKeys::Connection {
    /// Selects the root's raw key events on `name`.
    Connection(const std::string& name, std::string_view purpose)
        : owner{name, purpose}, display{owner.get()} {
        int event = 0;
        int error = 0;
        if (XQueryExtension(display, "XInputExtension", &xinputOpcode, &event, &error) == False) {
            throw std::runtime_error{"the X display has no XInput extension"};
        }
        int major = 2;
        int minor = 2;
        if (XIQueryVersion(display, &major, &minor) != Success) {
            throw std::runtime_error{"the X display has no XInput 2.2"};
        }
        std::vector<int> wanted(input::bindableKeys().begin(), input::bindableKeys().end());
        wanted.insert(wanted.end(), input::modifierKeys().begin(), input::modifierKeys().end());
        for (const int key : wanted) {
            const std::string keyName = input::x11Name(key);
            if (const KeySym keysym = XStringToKeysym(keyName.c_str()); keysym != NoSymbol) {
                if (const KeyCode code = XKeysymToKeycode(display, keysym); code != 0) {
                    keys[code] = key;
                }
            }
        }

        std::array<unsigned char, XIMaskLen(XI_LASTEVENT)> mask{};
        XISetMask(mask.data(), XI_RawKeyPress);
        XISetMask(mask.data(), XI_RawKeyRelease);
        XIEventMask eventMask{.deviceid = XIAllMasterDevices,
                              .mask_len = static_cast<int>(mask.size()),
                              .mask = mask.data()};
        XISelectEvents(display, DefaultRootWindow(display), &eventMask, 1);
        XFlush(display);
    }

    [[nodiscard]] bool lost() const noexcept {
        return owner.lost();
    }

    XDisplay owner;
    Display* display;
    int xinputOpcode{};
    /// The shell's key code (input::keys) for each X keycode that has one.
    std::map<int, int> keys;
};

GameKeys::GameKeys() : connection_{{}, &display::GameDisplay::x11Display, "for game shortcuts"} {
}

GameKeys::~GameKeys() = default;

std::vector<input::Action> GameKeys::poll(const input::Shortcuts& shortcuts) {
    std::vector<input::Action> actions;
    Connection& connection = connection_.get();
    Display* display = connection.display;
    while (XPending(display) > 0) {
        XEvent event{};
        XNextEvent(display, &event);
        XGenericEventCookie& cookie = event.xcookie;
        if (cookie.type != GenericEvent || cookie.extension != connection.xinputOpcode ||
            XGetEventData(display, &cookie) == False) {
            continue;
        }
        const bool pressed = cookie.evtype == XI_RawKeyPress;
        const bool released = cookie.evtype == XI_RawKeyRelease;
        const int keycode = static_cast<const XIRawEvent*>(cookie.data)->detail;
        XFreeEventData(display, &cookie);
        if (!pressed && !released) {
            continue;
        }
        const auto known = connection.keys.find(keycode);
        if (known == connection.keys.end()) {
            continue;
        }
        if (const auto combo = chord_.key(known->second, pressed)) {
            if (const auto action = shortcuts.actionFor(*combo);
                action && input::worksInGame(*action)) {
                actions.push_back(*action);
            }
        }
    }
    return actions;
}

} // namespace opensu::session
