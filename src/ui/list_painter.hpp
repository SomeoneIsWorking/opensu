// list_painter — the words of Home's list: its rows, with the focused one's band, and its details
// pane, beside the tiles the grid paints in them.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "paint.hpp"

#include "interface_text.hpp"

namespace opensu::ui {

/// How the list's words are inked: the theme, and how far they have faded in.
struct ListStyle {
    bool dark{false};
    float alpha{1.0f};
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

class ListPainter {
  public:
    explicit ListPainter(InterfaceText& text) : text_{text} {
    }

    /// A row's band when focused, and its title and note.
    void paintRow(Canvas& canvas, const ListRow& row, const ListStyle& style);
    /// The details pane's title and lines.
    void paintDetails(Canvas& canvas, const ListDetails& details, const ListStyle& style);

  private:
    /// `text` cut at a character with an ellipsis so it is at most `width` wide at `size`.
    [[nodiscard]] std::string fitted(std::string_view text, float size, float width);

    InterfaceText& text_;
};

} // namespace opensu::ui
