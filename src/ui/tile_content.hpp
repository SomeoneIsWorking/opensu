// tile_content — what a shelf entry's tile shows, whatever style lays it out: its art, platform
// frame, names, logo and badges.
#pragma once

#include "library/shelf.hpp"
#include "tile.hpp"
#include "tile_painter.hpp"

namespace opensu::ui {

[[nodiscard]] TileKind kindOf(const library::ShelfItem& item) noexcept;

/// Fills `visual` with what `tile` shows.
void showTile(TileVisual& visual, const Tile& tile);

} // namespace opensu::ui
