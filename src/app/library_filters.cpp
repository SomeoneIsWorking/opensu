#include "library_filters.hpp"

namespace opensu::app {

const library::FilterChoices& LibraryFilters::choices() const {
    const std::uint64_t now = library_.changes().get();
    if (readAt_ != now) {
        choices_ = library::filterChoices(library_.games(), library_.sources(), tagNames_());
        readAt_ = now;
    }
    return choices_;
}

std::size_t LibraryFilters::count(const library::GameFilter& filter) const {
    const std::uint64_t now = library_.changes().get();
    const settings::Settings& chosen = preferences_.values();
    if (!counted_ || counted_->at != now || counted_->filter != filter ||
        counted_->hidden != chosen.hidden || counted_->folders != chosen.folders) {
        counted_ = Counted{
            .at = now,
            .filter = filter,
            .hidden = chosen.hidden,
            .folders = chosen.folders,
            .games = library::countHeld(library_.games(), filter, chosen.hidden, chosen.folders)};
    }
    return counted_->games;
}

} // namespace opensu::app
