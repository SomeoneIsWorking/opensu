#include "tile_content.hpp"

#include <variant>

namespace opensu::ui {

TileKind kindOf(const library::ShelfItem& item) noexcept {
    if (std::holds_alternative<library::Console>(item)) {
        return TileKind::Console;
    }
    if (std::holds_alternative<library::Launcher>(item)) {
        return TileKind::Launcher;
    }
    if (const auto* place = std::get_if<library::Place>(&item)) {
        return place->kind == library::PlaceKind::Friends ? TileKind::Friends : TileKind::Giveaways;
    }
    if (std::holds_alternative<library::AddTile>(item)) {
        return TileKind::Add;
    }
    if (std::holds_alternative<library::FolderTile>(item)) {
        return TileKind::Folder;
    }
    return TileKind::Game;
}

std::string nameOf(const Tile& tile) {
    if (const auto* game = std::get_if<library::Game>(&tile.item)) {
        return game->title;
    }
    return tile.title;
}

void showTile(TileVisual& visual, const Tile& tile) {
    visual.art = tile.art();
    visual.icon = tile.icon.texture();
    visual.platform = tile.platform;
    const auto* launcher = std::get_if<library::Launcher>(&tile.item);
    visual.loading = tile.awaitingArt() || (launcher != nullptr && launcher->loading &&
                                            launcher->source != library::Source::Remote);
    if (const auto* game = std::get_if<library::Game>(&tile.item)) {
        visual.title = game->title;
        if (tile.runner) {
            visual.runner = tile.runner->icon;
            visual.runnerPicture = tile.runnerPicture.texture();
            visual.runnerLetters = tile.runner->letters;
            visual.runnerRemote = tile.runner->remote;
        }
        visual.greyed = !game->installed;
        visual.update = game->updateAvailable || game->updateOnCopy;
        visual.playing = library::runsOnItsHost(*game) || game->seats.suspended;
        visual.suspended = game->seats.suspended;
        visual.installing = tile.installing;
        if (game->source == library::Source::Rom) {
            visual.console = game->sourceId;
        }
    } else {
        if (const auto* console = std::get_if<library::Console>(&tile.item)) {
            visual.console = console->system;
        }
        visual.title = tile.title;
        visual.caption = tile.caption;
        visual.logo = tile.logo;
        visual.kind = kindOf(tile.item);
    }
}

} // namespace opensu::ui
