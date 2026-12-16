#include "section_view.hpp"

#include <algorithm>

namespace opensu::ui {

Presentation presentationOf(library::Section section, library::LibraryMode library,
                            config::HomeMode home) noexcept {
    if (section == library::Section::Home) {
        return home == config::HomeMode::List ? Presentation::List : Presentation::Grid;
    }
    switch (library) {
    case library::LibraryMode::Standard:
        return Presentation::Grid;
    case library::LibraryMode::Xmb:
        return Presentation::Xmb;
    case library::LibraryMode::Carousel:
        return Presentation::Carousel;
    }
    return Presentation::Grid;
}

std::size_t visibleTiles(library::Section section, library::LibraryMode library,
                         config::HomeMode home, std::size_t items) noexcept {
    const Presentation shown = presentationOf(section, library, home);
    if (shown == Presentation::Xmb || shown == Presentation::Carousel) {
        return std::min(items, 2 * railNeighbours + 1);
    }
    return std::min(items, static_cast<std::size_t>(gridViewport.rows * gridViewport.columns));
}

} // namespace opensu::ui
