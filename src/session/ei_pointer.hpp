// ei_pointer — a pointer made in Gamescope through its input-emulation socket (libei), as the
// "gamescope-picture-pointer" client our Gamescope fork maps over its PipeWire stream's frame: an
// absolute point is a fraction of the streamed picture, taken through Gamescope's own fit of the
// focused window, so bars fall outside it and a window larger than the screen is reached whole.
// Relative motion is Gamescope's own pointer motion, which a game's pointer lock keeps. Input
// before Gamescope has handed over its device is dropped, except the last absolute point, sent
// once it has. Called from one thread only.
#pragma once

#include <memory>
#include <string>

namespace paintedwall::session {

class EiPointer {
  public:
    /// Connects to the libei socket `socket` (relative to XDG_RUNTIME_DIR unless absolute); throws
    /// std::runtime_error when it cannot.
    explicit EiPointer(const std::string& socket);
    ~EiPointer();
    EiPointer(const EiPointer&) = delete;
    EiPointer& operator=(const EiPointer&) = delete;
    EiPointer(EiPointer&&) = delete;
    EiPointer& operator=(EiPointer&&) = delete;

    /// Moves the pointer to `x`, `y` across the streamed picture, each 0 to 1.
    void move(double x, double y);
    /// Moves the pointer by `dx`, `dy` counts, as a mouse does.
    void nudge(int dx, int dy);
    /// Presses or lets go of the evdev button `button` (`BTN_LEFT` and on).
    void button(unsigned button, bool down);
    /// Turns the wheel by `notches`, positive away from the player.
    void wheel(int notches);
    /// Sends what was made since the last flush as one frame.
    void flush();

  private:
    struct Connection;
    std::unique_ptr<Connection> connection_;
};

} // namespace paintedwall::session
