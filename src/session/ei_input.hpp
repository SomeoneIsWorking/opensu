// ei_input — a pointer and keyboard made in Gamescope through its input-emulation socket (libei).
// The "gamescope-picture-pointer" client is mapped by our Gamescope fork over its PipeWire stream's
// frame: an absolute point is a fraction of the streamed picture, taken through Gamescope's own fit
// of the focused window, so bars fall outside it and a window larger than the screen is reached
// whole. Relative motion is Gamescope's own pointer motion, which a game's pointer lock keeps. Keys
// are evdev codes, which Gamescope gives the focused window under its own key map. Input before
// Gamescope has handed over its device is dropped, except the last absolute point, sent once it
// has. Opened again after the stage restarts, with nothing held. Called from one thread only.
#pragma once

#include <chrono>
#include <memory>

#include "display/game_display.hpp"
#include "reconnecting.hpp"

namespace opensu::session {

class EiInput {
  public:
    /// The client name the fork maps over its stream's picture.
    static constexpr const char* pictureClient = "gamescope-picture-pointer";

    /// Connects to the input emulation of the Gamescope `display` as `client`; throws
    /// std::runtime_error when it cannot.
    EiInput(const display::GameDisplaySource& display, const char* client);
    ~EiInput();
    EiInput(const EiInput&) = delete;
    EiInput& operator=(const EiInput&) = delete;
    EiInput(EiInput&&) = delete;
    EiInput& operator=(EiInput&&) = delete;

    /// Waits up to `limit` for Gamescope's device; false when it has not come or the
    /// stage is away.
    bool awaitReady(std::chrono::milliseconds limit);

    /// Moves the pointer to `x`, `y` across the streamed picture, each 0 to 1.
    void move(double x, double y);
    /// Moves the pointer by `dx`, `dy` counts, as a mouse does.
    void nudge(int dx, int dy);
    /// Presses or lets go of the evdev button `button` (`BTN_LEFT` and on).
    void button(unsigned button, bool down);
    /// Turns the wheel by `notches`, positive away from the player.
    void wheel(int notches);
    /// Presses or lets go of the evdev key `key`.
    void key(unsigned key, bool down);
    /// Sends what was made since the last flush as one frame.
    void flush();

  private:
    struct Connection;
    Reconnecting<Connection> connection_;
};

} // namespace opensu::session
