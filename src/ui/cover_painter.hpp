// cover_painter — a shelf tile as a plain cover on a dark home style: a game's art cut to the
// shape, or whole on a card when a cut would lose too much of it; the tile's own drawing for
// anything else. No frame, no badges.
#pragma once

#include "gpu2d/ui/typesetter.hpp"

#include "config/cover_behind.hpp"
#include "console_art.hpp"
#include "paint.hpp"
#include "round_shape.hpp"
#include "theme/interface_theme.hpp"
#include "tile.hpp"
#include "tile_painter.hpp"
#include "vector_icon.hpp"

namespace opensu::ui {

class CoverPainter {
  public:
    CoverPainter(IconAtlas& icons, ConsoleArt& consoleArt, gpu2d::ui::Typesetter& text) noexcept
        : tiles_{icons, consoleArt, text} {
    }

    void setTheme(const theme::InterfaceTheme& tokens) noexcept {
        tiles_.setTheme(tokens);
    }

    /// What the card shows round a cover standing whole.
    void setCoverBehind(config::CoverBehind behind) noexcept {
        behind_ = behind;
    }

    /// Where a cover stands and how.
    struct Look {
        RoundRect shape;
        float alpha{1.0f};
        /// What the style stands on, which a game not installed fades into.
        Colour ground{};
        /// The clock a spinner turns by.
        double seconds{};
        /// Pixels per dp.
        float dp{1.0f};
    };
    void paint(Canvas& canvas, const Tile& tile, const Look& look);

  private:
    void paintArt(Canvas& canvas, const Tile& tile, const Look& look) const;

    TilePainter tiles_;
    config::CoverBehind behind_{config::CoverBehind::Plain};
};

} // namespace opensu::ui
