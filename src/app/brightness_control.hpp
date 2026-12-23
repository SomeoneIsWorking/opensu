// brightness_control — the one owner of the display brightness. Applies the changes openSU's own
// controls make and watches for the ones made elsewhere (the desktop, a brightness key), so what
// shows the brightness watches `observed`. Wraps the backlight, which a machine may not have;
// without one there is no brightness row anywhere.
#pragma once

#include <chrono>
#include <optional>
#include <string>

#include "host/backlight.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

/// How much one brightness step moves.
inline constexpr int brightnessStep = 5;
/// How often `poll` looks for a change made elsewhere.
inline constexpr std::chrono::milliseconds brightnessPollInterval{500};

class BrightnessControl {
  public:
    /// `backlight` may be null; it outlives the control.
    explicit BrightnessControl(host::Backlight* backlight);

    [[nodiscard]] bool available() const noexcept {
        return backlight_ != nullptr;
    }
    /// The brightness last read or set, 0 to 100; nothing without a backlight or when it cannot
    /// be read.
    [[nodiscard]] const std::optional<int>& percent() const noexcept {
        return level_.get();
    }
    /// The same to watch.
    [[nodiscard]] const observe::Observable<std::optional<int>>& observed() const noexcept {
        return level_;
    }
    /// Reads the backlight now.
    void refresh();
    /// Reads it again once the interval has passed since the last time.
    void poll(std::chrono::steady_clock::time_point now);
    /// Sets the brightness; empty when done, else why not.
    std::string set(int percent);
    /// Moves the brightness by `delta` percent.
    std::string step(int delta);

  private:
    host::Backlight* backlight_;
    observe::Observable<std::optional<int>> level_;
    std::chrono::steady_clock::time_point lastRead_;
};

} // namespace opensu::app
