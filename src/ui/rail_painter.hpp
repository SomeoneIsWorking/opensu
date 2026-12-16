// rail_painter — what an XMB and a Carousel draw besides their tiles: the XMB's left column (the
// section icon in the focused console's colours, or the console's own card inside it, and the
// marker pointing at the focused tile), the focused tile's title, and the Carousel's marker under
// a focused game (navigation.md §5.3, §5.4); and Home's list rows and its details pane, beside the
// tiles the grid paints in them.
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "paint.hpp"

#include "interface_text.hpp"
#include "library/shelf.hpp"
#include "platform.hpp"
#include "rail_layout.hpp"
#include "vector_icon.hpp"

namespace opensu::ui {

/// How the rail's extras are inked: the theme, and how far they have faded in.
struct RailStyle {
    bool dark{false};
    float alpha{1.0f};
};

/// What the left column's icon takes its colours from.
struct Focused {
    /// A key for the colours: the console's system, or empty.
    std::string key;
    /// The platform whose stroke gives them, or null.
    const Platform* platform{nullptr};
};

/// One row of Home's list: its words, right of the art square the grid paints.
struct ListRow {
    Rect row;
    std::string title;
    std::string note;
    bool focused{false};
    float dp{1.0f};
};

/// The list's details pane: the focused tile's name and lines, from `top` down, under its art.
struct ListDetails {
    Rect pane;
    float top{};
    std::string title;
    std::vector<std::string> lines;
    float dp{1.0f};
};

class RailPainter {
  public:
    RailPainter(InterfaceText& text, IconAtlas& icons) : text_{text}, icons_{icons} {
    }

    /// The XMB's left column at a console list: the icon in the colours of the focused tile's
    /// border (a console's own card, else its platform's stroke, else the icon's own) with the
    /// marker beside it.
    void paintColumn(Canvas& canvas, const XmbLayout& layout, const Focused& focused,
                     const RailStyle& style);

    /// The marker alone, for the column inside a console, where a card stands in the icon's place.
    void paintColumnMarker(Canvas& canvas, const XmbLayout& layout, const RailStyle& style) const;

    /// The focused tile's title, right of it in an XMB or centred over a Carousel.
    void paintTitle(Canvas& canvas, const XmbLayout& layout, std::string_view title,
                    const RailStyle& style);
    void paintTitle(Canvas& canvas, const CarouselLayout& layout, std::string_view title,
                    const RailStyle& style);

    /// A list row's band when focused, and its title and note.
    void paintListRow(Canvas& canvas, const ListRow& row, const RailStyle& style);
    /// The details pane's title and lines.
    void paintDetails(Canvas& canvas, const ListDetails& details, const RailStyle& style);

    /// The marker under the Carousel's focused game.
    void paintRowMarker(Canvas& canvas, const CarouselLayout& layout, const RailStyle& style) const;

  private:
    /// The Library icon's colours swapped for `focused`'s border, read once per key; none keeps
    /// its own.
    const std::vector<svg::ColourSwap>& swapsFor(const Focused& focused);
    /// Where a title stands: its x (left edge, or centre when `centred`), its capitals' top and
    /// height, and the dp the shadow is sized by.
    struct TitleBox {
        float x;
        float capTop;
        float capHeight;
        float dp;
        bool centred;
    };
    void drawTitle(Canvas& canvas, std::string_view title, const TitleBox& box,
                   const RailStyle& style);
    /// `text` cut at a character with an ellipsis so it is at most `width` wide at `size`.
    [[nodiscard]] std::string fitted(std::string_view text, float size, float width);

    InterfaceText& text_;
    IconAtlas& icons_;
    std::map<std::string, std::vector<svg::ColourSwap>, std::less<>> swaps_;
};

} // namespace opensu::ui
