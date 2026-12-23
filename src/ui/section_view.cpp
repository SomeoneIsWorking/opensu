#include "section_view.hpp"

#include <algorithm>

namespace opensu::ui {

Presentation presentationOf(library::Section section, config::HomeMode home) noexcept {
    return section == library::Section::Home && home == config::HomeMode::List ? Presentation::List
                                                                               : Presentation::Grid;
}

std::size_t visibleTiles(std::size_t items) noexcept {
    return std::min(items, static_cast<std::size_t>(gridViewport.rows * gridViewport.columns));
}

} // namespace opensu::ui
