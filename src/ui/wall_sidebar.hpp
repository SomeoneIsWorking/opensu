// wall_sidebar — Wall's sidebar: a rail of icons at the left that opens to names over the covers
// while the focus is in it. The consoles and the stores each stand under one entry, which A opens
// in place. On a narrow window it is not there until it opens.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/typesetter.hpp"

#include "console_art.hpp"
#include "home_layout.hpp"
#include "night_colours.hpp"
#include "paint.hpp"
#include "tile_motion.hpp"
#include "vector_icon.hpp"
#include "wall_places.hpp"

namespace opensu::ui {

class WallSidebar {
  public:
    /// What it stands in: the window, the pixels its edges keep clear and pixels per unit.
    struct Frame {
        float height{};
        float left{};
        float top{};
        float bottom{};
        float unit{1.0f};
        bool narrow{false};
    };

    WallSidebar(gpu2d::ui::Typesetter& text, IconAtlas& icons, ConsoleArt& consoleArt) noexcept
        : text_{text}, icons_{icons}, consoleArt_{consoleArt} {
    }

    void setFrame(const Frame& frame);
    /// The places and the one shown, by id. The focus keeps its place while that is listed.
    void setPlaces(std::vector<WallPlace> places, std::string shown);

    /// The focus comes in, on the place shown, or goes out; it opens and closes so.
    void enter();
    void leave();
    [[nodiscard]] bool open() const noexcept {
        return open_.target() > 0.0f;
    }
    /// The place with the focus.
    [[nodiscard]] const WallPlace* focused() const;
    [[nodiscard]] bool focusedIsShown() const;
    bool move(int by);
    /// Focuses the place `index` of `listed`; reports whether it moved.
    bool focus(std::size_t index);
    /// Shows or hides the places under the focused group.
    void toggleGroup();

    /// The places as they stand: those under a group while it shows them.
    [[nodiscard]] std::vector<const WallPlace*> listed() const;
    /// The listed place under the point; nothing between two.
    [[nodiscard]] std::optional<std::size_t> at(Point at) const;
    /// Whether the point is on the sidebar.
    [[nodiscard]] bool covers(Point at) const;
    /// Moves the list `by` pixels with a finger, and lets it go at `velocity`.
    void drag(float by);
    void release(float by);

    void step(float dtMs);
    void settle();
    [[nodiscard]] bool moving() const noexcept {
        return !open_.settled() || !scroll_.settled();
    }
    /// What it is drawn by besides its places: how far open, how far scrolled.
    [[nodiscard]] float openness() const noexcept {
        return open_.value();
    }
    [[nodiscard]] float scroll() const noexcept {
        return scroll_.value();
    }

    void paint(Canvas& canvas, const NightColours& colours, float alpha) const;

  private:
    /// How it lies `open` of the way, 0 to 1: the listed places' boxes in their order, were the
    /// list not scrolled, the whole, the part the list scrolls in over the foot, and how far it
    /// can.
    [[nodiscard]] std::vector<Rect> boxes(float open) const;
    [[nodiscard]] Rect body(float open) const;
    [[nodiscard]] Rect listArea(float open) const;
    [[nodiscard]] float mostScroll(float open) const;
    /// Where they stand now.
    [[nodiscard]] std::vector<Rect> placed() const;
    /// Scrolls to the listed place `id` as it will lie once it has opened or closed.
    void keepInView(std::string_view id);
    [[nodiscard]] std::size_t indexOf(std::string_view id) const;
    void paintPlace(Canvas& canvas, const WallPlace& place, const Rect& box,
                    const NightColours& colours, float alpha) const;
    void paintMark(Canvas& canvas, const WallPlace& place, Point centre, Colour ink) const;

    gpu2d::ui::Typesetter& text_;
    IconAtlas& icons_;
    ConsoleArt& consoleArt_;
    Frame frame_;
    std::vector<WallPlace> places_;
    std::string shown_;
    /// The id of the place with the focus, and of the group that shows what is under it.
    std::string focus_;
    std::string group_;
    bool within_{false};
    /// 0 closed to 1 open.
    motion::VisualIndexEaser open_;
    /// In units.
    motion::VisualIndexEaser scroll_;
};

} // namespace opensu::ui
