#include "window_titles.hpp"

#include <memory>
#include <string_view>

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>

#include "window_focus.hpp"
#include "x_display.hpp"

namespace opensu::session {
namespace {

struct XFreed {
    void operator()(unsigned char* value) const noexcept {
        XFree(value);
    }
};

} // namespace

struct WindowTitles::Connection {
    Connection(const std::string& name, std::string_view purpose)
        : owner{name, purpose}, utf8Name{XInternAtom(owner.get(), "_NET_WM_NAME", False)},
          utf8Text{XInternAtom(owner.get(), "UTF8_STRING", False)} {
    }

    [[nodiscard]] bool lost() const noexcept {
        return owner.lost();
    }

    /// The text property `name` of `window` in UTF-8; empty when it has none.
    [[nodiscard]] std::string text(Window window, Atom name) const {
        XTextProperty property{};
        if (XGetTextProperty(owner.get(), window, &property, name) == 0) {
            return {};
        }
        const std::unique_ptr<unsigned char, XFreed> value{property.value};
        if (value == nullptr || property.format != 8) {
            return {};
        }
        if (property.encoding == utf8Text) {
            return reinterpret_cast<const char*>(value.get());
        }
        char** list = nullptr;
        int count = 0;
        const int left = Xutf8TextPropertyToTextList(owner.get(), &property, &list, &count);
        std::string converted;
        if (left >= Success && list != nullptr && count > 0) {
            converted = list[0];
        }
        if (list != nullptr) {
            XFreeStringList(list);
        }
        return converted;
    }

    XDisplay owner;
    Atom utf8Name;
    Atom utf8Text;
};

WindowTitles::WindowTitles(const display::GameDisplaySource& display)
    : connection_{display, &display::GameDisplay::x11Display, "to read window titles"} {
}

WindowTitles::~WindowTitles() = default;

std::string WindowTitles::of(std::uint64_t window) {
    if (isXdgWindow(window)) {
        return {};
    }
    const Connection& connection = connection_.get();
    std::string title = connection.text(static_cast<Window>(window), connection.utf8Name);
    return title.empty() ? connection.text(static_cast<Window>(window), XA_WM_NAME) : title;
}

} // namespace opensu::session
