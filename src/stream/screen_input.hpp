// screen_input — keys and a pointer played into a Gamescope as if from its own keyboard and mouse,
// through its input emulation: keys (USB usages, as evdev keys) and the pointer over the streamed
// picture, so they reach the window it focused and never the desktop. Each state arrives whole;
// only what changed is done. Called from one thread only.
#pragma once

#include <memory>
#include <string>

#include "stream_wire.hpp"

namespace paintedwall::stream {

class ScreenInput {
  public:
    /// The Gamescope the keys and pointer go to.
    struct Screen {
        /// Its Wayland display, for the game's window (`GameWindow`).
        std::string waylandDisplay;
        /// Its libei socket (`LIBEI_SOCKET`), for the keys and the pointer.
        std::string eiSocket;
    };

    /// Opens `screen`'s keyboard and pointer; throws `std::runtime_error` saying why it cannot.
    explicit ScreenInput(const Screen& screen);
    /// Lets go of everything held.
    ~ScreenInput();
    ScreenInput(const ScreenInput&) = delete;
    ScreenInput& operator=(const ScreenInput&) = delete;
    ScreenInput(ScreenInput&&) = delete;
    ScreenInput& operator=(ScreenInput&&) = delete;

    void keys(const wire::KeyState& state);
    void mouse(const wire::MouseState& state);
    /// Lets go of every key and button held.
    void release();

  private:
    /// The X display and the pointer, and what each was last given.
    struct Devices;
    std::unique_ptr<Devices> devices_;
};

} // namespace paintedwall::stream
