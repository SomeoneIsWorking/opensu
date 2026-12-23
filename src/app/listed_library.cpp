#include "listed_library.hpp"

#include <algorithm>
#include <utility>

namespace opensu::app {

const library::Game* ListedLibrary::find(const std::string& id) const {
    const auto found = std::ranges::find(games_, id, &library::Game::id);
    return found == games_.end() ? nullptr : &*found;
}

void ListedLibrary::list(library::CatalogSnapshot catalog) {
    games_ = std::move(catalog.games);
    sources_ = std::move(catalog.sources);
    installed_ = static_cast<std::size_t>(std::ranges::count_if(games_, &library::Game::installed));
    pairedRunning_ =
        static_cast<std::size_t>(std::ranges::count_if(games_, [](const library::Game& game) {
            return library::runsOnItsHost(game);
        }));
    ++listings_;
    changes_.set(changes_.get() + 1);
}

void ListedLibrary::keepWideArt(const std::string& id, const std::filesystem::path& wide,
                                const std::filesystem::path& logo) {
    const auto game = std::ranges::find(games_, id, &library::Game::id);
    if (game == games_.end()) {
        return;
    }
    if (!wide.empty()) {
        game->artworkWide = wide;
    }
    if (!logo.empty()) {
        game->logo = logo;
    }
}

} // namespace opensu::app
