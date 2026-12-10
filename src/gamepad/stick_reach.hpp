// stick_reach — how far a stick has reached in each of the gate's directions since it was last
// cleared, as games get it: what the check screen draws so a calibration's weak directions show.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "pad_calibration.hpp"
#include "pad_translator.hpp"

namespace opensu::gamepad {

class StickReach {
  public:
    /// A direction and how far the stick reached there, 1 being the circle.
    struct Weakest {
        /// Degrees from straight right, turning down (the pad's y grows downwards).
        float degrees{};
        float reach{};
    };

    /// The stick at (`x`, `y`) on `virtualStick`'s scale.
    void add(std::int32_t x, std::int32_t y) noexcept;
    void clear() noexcept;
    /// The farthest reach in each direction; 0 where it has not been.
    [[nodiscard]] const std::array<float, gateDirections>& reach() const noexcept {
        return reach_;
    }
    /// The direction reached least, once the stick has been near its edge in most directions.
    [[nodiscard]] std::optional<Weakest> weakest() const noexcept;

  private:
    std::array<float, gateDirections> reach_{};
};

} // namespace opensu::gamepad
