// tile_content — what a shelf entry's tile shows, whatever style lays it out: its art, platform
// frame, names, logo and badges.
#pragma once

#include <string>

#include "library/shelf.hpp"
#include "tile.hpp"
#include "tile_painter.hpp"

namespace opensu::ui {

[[nodiscard]] TileKind kindOf(const library::ShelfItem& item) noexcept;

/// What a tile is called: its game's title, else its own.
[[nodiscard]] std::string nameOf(const Tile& tile);

/// Fills `visual` with what `tile` shows.
void showTile(TileVisual& visual, const Tile& tile);

} // namespace opensu::ui
