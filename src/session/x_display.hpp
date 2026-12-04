// x_display — an X display connection, closed with it. Xlib ends the process on a failed request
// or a broken connection; here a failed request is logged, and a broken connection is logged and
// its calls fail until its owner lets it go (`XReconnecting` opens it again).
#pragma once

#include <string>
#include <string_view>

#include <X11/Xlib.h>

namespace paintedwall::session {

class XDisplay {
  public:
    /// Opens `name` (empty: the session's display) for `purpose`, as said in errors and logs;
    /// throws when it cannot.
    XDisplay(const std::string& name, std::string_view purpose);
    ~XDisplay();

    XDisplay(const XDisplay&) = delete;
    XDisplay& operator=(const XDisplay&) = delete;
    XDisplay(XDisplay&&) = delete;
    XDisplay& operator=(XDisplay&&) = delete;

    [[nodiscard]] Display* get() const noexcept {
        return display_;
    }
    /// Whether the connection broke; its calls fail from then on.
    [[nodiscard]] bool lost() const noexcept {
        return lost_;
    }

  private:
    /// Xlib's process-wide handlers, whose defaults exit: a failed request, as one naming a window
    /// that just closed, and a broken connection, before a display's own handler is reached.
    static int onRequestError(Display* display, XErrorEvent* error);
    static int onIoError(Display* display);
    static void onLost(Display* display, void* self);

    std::string purpose_;
    Display* display_{};
    bool lost_{false};
};

} // namespace paintedwall::session
