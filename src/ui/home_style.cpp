#include "home_style.hpp"

#include <variant>

#include "runner_mark.hpp"
#include "tile_content.hpp"

namespace opensu::ui {

const Tile* HomeStyle::focusedTile() const {
    const std::size_t index = focusIndex();
    return index < tiles().size() ? &tiles()[index] : nullptr;
}

const library::ShelfItem* HomeStyle::focusedItem() const {
    const Tile* tile = focusedTile();
    return tile == nullptr ? nullptr : &tile->item;
}

const library::Game* HomeStyle::focusedGame() const {
    return std::get_if<library::Game>(focusedItem());
}

std::optional<library::Folder> HomeStyle::focusedFolder() const {
    const library::ShelfItem* item = focusedItem();
    return item == nullptr ? std::nullopt : library::folderOf(*item);
}

const library::Place* HomeStyle::focusedPlace() const {
    return std::get_if<library::Place>(focusedItem());
}

const library::AddTile* HomeStyle::focusedAdd() const {
    return std::get_if<library::AddTile>(focusedItem());
}

std::string HomeStyle::focusedTitle() const {
    const Tile* tile = focusedTile();
    return tile == nullptr ? std::string{} : nameOf(*tile);
}

std::string HomeStyle::focusedHeading() const {
    if (tiles().empty()) {
        // The spinner says the library is loading; no words with it.
        return shelf_.showsLibraryLoading() ? std::string{} : "Nothing here yet";
    }
    std::string title = focusedTitle();
    if (const library::Game* game = focusedGame()) {
        if (const std::string where = whereElse(*game); !where.empty()) {
            title += " \xC2\xB7 " + where;
        }
    }
    return title;
}

} // namespace opensu::ui
