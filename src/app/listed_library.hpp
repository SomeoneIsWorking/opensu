// listed_library — the library as openSU shows it: the games of the catalog last read with what is
// known of them besides (`amend`: Steam's facts, play times, default versions), each store's state,
// and how many are installed or run on a paired openSU. One thread only: the loop's.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "library/game.hpp"

namespace opensu::app {

class ListedLibrary {
  public:
    [[nodiscard]] const std::vector<library::Game>& games() const noexcept {
        return games_;
    }
    /// Each store's state from the last catalog read.
    [[nodiscard]] const std::vector<library::SourceStatus>& sources() const noexcept {
        return sources_;
    }
    /// How many of the games are installed.
    [[nodiscard]] std::size_t installed() const noexcept {
        return installed_;
    }
    /// How many run on the paired openSU they are listed from.
    [[nodiscard]] std::size_t pairedRunning() const noexcept {
        return pairedRunning_;
    }
    /// Counts the catalogs taken.
    [[nodiscard]] std::uint64_t listings() const noexcept {
        return listings_;
    }
    /// The game `id`, or null.
    [[nodiscard]] const library::Game* find(const std::string& id) const;

    /// Takes a catalog read.
    void list(library::CatalogSnapshot catalog);
    /// Has `change` add to the games what is known of them now; it neither adds nor drops one.
    template <typename Change> void amend(Change change) {
        change(games_);
    }
    /// Gives the game `id` the wide art and logo saved for it, whichever is there.
    void keepWideArt(const std::string& id, const std::filesystem::path& wide,
                     const std::filesystem::path& logo);

  private:
    std::vector<library::Game> games_;
    std::vector<library::SourceStatus> sources_;
    std::size_t installed_{0};
    std::size_t pairedRunning_{0};
    std::uint64_t listings_{0};
};

} // namespace opensu::app
