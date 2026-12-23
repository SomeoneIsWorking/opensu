// screen_pointer — RETRO_DEVICE_POINTER: the fingers on the game's picture that no touch control
// took, and the mouse with its left button held, where they are on the core's whole frame. A core
// with a touch screen in its frame (melonDS DS, Azahar) finds its own screen there.
#pragma once

#include <cstdint>
#include <vector>

#include "touch/touch_surface.hpp"

namespace opensu::retro {

class ScreenPointer {
  public:
    /// The frame is drawn at `picture`, in the target's pixels.
    void shownAt(const touch::Box& picture) noexcept {
        picture_ = picture;
    }
    /// Takes a finger; one that went down off the picture points at nothing until it lifts.
    void take(const touch::Finger& finger);
    /// Every finger lifts.
    void release();
    /// The core ran a frame: what lifted since it went down is let go now, so a tap shorter than a
    /// frame is still read once.
    void ran();

    /// What the core reads: RETRO_DEVICE_ID_POINTER_X or _Y of finger `index`, from -0x7fff to
    /// 0x7fff across the frame, whether it is down, or how many are.
    [[nodiscard]] std::int16_t state(unsigned index, unsigned id) const;

  private:
    struct Point {
        std::uint64_t finger{0};
        float x{0.0F};
        float y{0.0F};
        bool lifted{false};
        bool read{false};
    };

    touch::Box picture_{};
    std::vector<Point> points_;
};

} // namespace opensu::retro
