// wall_rail — Wall's rail of icons at the left: the Guide menu's three lines, then every place that
// stands under no other. The one under the mouse says its name. A narrow window has none.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/typesetter.hpp"

#include "console_art.hpp"
#include "home_layout.hpp"
#include "home_places.hpp"
#include "night_colours.hpp"
#include "paint.hpp"
#include "tile_motion.hpp"
#include "vector_icon.hpp"

namespace opensu::ui {

class WallRail {
  public:
    /// What it stands in: the window, the pixels its edges keep clear and pixels per unit.
    struct Frame {
        float height{};
        float left{};
        float top{};
        float bottom{};
        float unit{1.0f};
        /// No rail: the window is too narrow for one.
        bool narrow{false};
    };

    WallRail(gpu2d::ui::Typesetter& text, IconAtlas& icons, ConsoleArt& consoleArt) noexcept
        : text_{text}, icons_{icons}, consoleArt_{consoleArt} {
    }

    void setFrame(const Frame& frame);
    /// Takes `places` (`homePlaces`) and the id of the one shown.
    void setPlaces(const std::vector<HomePlace>& places, const std::string& shown);

    [[nodiscard]] const std::vector<HomePlace>& listed() const noexcept {
        return listed_;
    }
    /// The entry under the point; nothing between two.
    [[nodiscard]] std::optional<std::size_t> at(Point at) const;
    /// Whether the point is on the rail.
    [[nodiscard]] bool covers(Point at) const;
    /// Moves the list `by` pixels with a finger, and lets it go `by` pixels further on.
    void drag(float by);
    void release(float by);

    void step(float dtMs);
    void settle();
    [[nodiscard]] bool moving() const noexcept {
        return !scroll_.settled();
    }
    [[nodiscard]] float scroll() const noexcept {
        return scroll_.value();
    }

    /// `pointed` is the entry under the mouse, which shows its name.
    void paint(Canvas& canvas, const NightColours& colours, std::optional<std::size_t> pointed,
               float alpha) const;

  private:
    [[nodiscard]] Rect body() const noexcept;
    /// The entries' boxes in their order, were the list not scrolled.
    [[nodiscard]] std::vector<Rect> boxes() const;
    /// Where they stand now.
    [[nodiscard]] std::vector<Rect> placed() const;
    /// The part the list scrolls in.
    [[nodiscard]] Rect listArea() const;
    [[nodiscard]] float mostScroll() const;

    /// The name of the entry whose box is `box`, beside it.
    void paintName(Canvas& canvas, const NightColours& colours, const std::string& name,
                   const Rect& box, float alpha) const;

    gpu2d::ui::Typesetter& text_;
    IconAtlas& icons_;
    ConsoleArt& consoleArt_;
    Frame frame_;
    std::vector<HomePlace> listed_;
    /// The entry of the place shown, or of the group it is under.
    std::string shown_;
    /// In units.
    motion::VisualIndexEaser scroll_;
};

} // namespace opensu::ui
