// paint — what the painters draw with: gpu2d's canvas, its colours and points, the layout's Rect as
// the canvas takes it, and scopes that clip or scale what is drawn inside them.
#pragma once

#include <cstdint>

#include "gpu2d/canvas.hpp"
#include "gpu2d/geometry.hpp"
#include "gpu2d/texture.hpp"

#include "home_layout.hpp"

namespace opensu::ui {

using Canvas = gpu2d::Canvas;
using Colour = gpu2d::Colour;
using Point = gpu2d::Point;

inline constexpr Colour white{255, 255, 255, 255};
inline constexpr Colour black{0, 0, 0, 255};

/// An opaque colour from 0xRRGGBB.
[[nodiscard]] constexpr Colour unpack(std::uint32_t rgb) noexcept {
    return Colour{static_cast<std::uint8_t>((rgb >> 16U) & 0xffu),
                  static_cast<std::uint8_t>((rgb >> 8U) & 0xffu),
                  static_cast<std::uint8_t>(rgb & 0xffu), 255};
}

/// The layout's rectangle as the canvas takes it.
[[nodiscard]] constexpr gpu2d::Rect onCanvas(const Rect& rect) noexcept {
    return gpu2d::Rect{rect.x, rect.y, rect.width, rect.height};
}

/// The corner radius a `roundness` gives `rect`: 0 square, 1 half its shorter side.
[[nodiscard]] constexpr float cornerRadius(const Rect& rect, float roundness) noexcept {
    const float shorter = rect.width < rect.height ? rect.width : rect.height;
    const float clamped = roundness < 0.0f ? 0.0f : (roundness > 1.0f ? 1.0f : roundness);
    return shorter * clamped * 0.5f;
}

/// The whole of `texture`, as an image's source rectangle.
[[nodiscard]] constexpr gpu2d::Rect wholeOf(const gpu2d::Texture& texture) noexcept {
    return gpu2d::Rect{0.0f, 0.0f, static_cast<float>(texture.width()),
                       static_cast<float>(texture.height())};
}

/// Clips what is drawn to `area` (whole pixels inside it, within any clip already pushed) for as
/// long as it lives.
class ScopedClip {
  public:
    ScopedClip(Canvas& canvas, const Rect& area) : canvas_{canvas} {
        canvas_.pushClip(onCanvas(area));
    }
    ~ScopedClip() {
        canvas_.popClip();
    }
    ScopedClip(const ScopedClip&) = delete;
    ScopedClip& operator=(const ScopedClip&) = delete;
    ScopedClip(ScopedClip&&) = delete;
    ScopedClip& operator=(ScopedClip&&) = delete;

  private:
    Canvas& canvas_;
};

/// Draws what follows scaled about a point for as long as it lives, as a panel grows in or
/// shrinks out.
class PanelScope {
  public:
    PanelScope(Canvas& canvas, Point about, float scale) : canvas_{canvas} {
        canvas_.pushTransform(gpu2d::Transform::scaleAbout(about, scale));
    }
    ~PanelScope() {
        canvas_.popTransform();
    }
    PanelScope(const PanelScope&) = delete;
    PanelScope& operator=(const PanelScope&) = delete;
    PanelScope(PanelScope&&) = delete;
    PanelScope& operator=(PanelScope&&) = delete;

  private:
    Canvas& canvas_;
};

/// The interface's palette.
namespace palette {
inline constexpr Colour ground{0xf4, 0xf3, 0xf7, 255};
inline constexpr Colour panel{0xff, 0xff, 0xff, 255};
inline constexpr Colour ink{0x2b, 0x27, 0x33, 255};
inline constexpr Colour inkSoft{0x6f, 0x68, 0x80, 255};
/// The focus outline and what is chosen.
inline constexpr Colour control{0x6D, 0x4B, 0xE8, 255};
/// The two ends a slider's fill runs between.
inline constexpr Colour fillStart{0x27, 0xC4, 0xF5, 255};
inline constexpr Colour fillEnd{0x7C, 0x5C, 0xF6, 255};
/// A chosen entry, the lit part of a focused row.
inline constexpr Colour chosen{0xE4, 0xDD, 0xFA, 255};
/// A switch's "off" and a slider's track.
inline constexpr Colour off{0xCF, 0xC9, 0xDE, 255};
} // namespace palette

} // namespace opensu::ui
