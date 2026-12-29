// library_filters — what the listed library offers to filter by, and how many games a filter holds.
// Screens ask every frame, so an answer is kept until what it was read from changes.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include "library/game_filter.hpp"
#include "library/library_query.hpp"
#include "library/player_folders.hpp"
#include "listed_library.hpp"
#include "preferences.hpp"

namespace opensu::app {

class LibraryFilters {
  public:
    /// The names of the store tags by id; a change of them counts as one of the library's.
    using TagNames = std::function<std::map<std::uint32_t, std::string>()>;

    LibraryFilters(const ListedLibrary& library, const Preferences& preferences, TagNames tagNames)
        : library_{library}, preferences_{preferences}, tagNames_{std::move(tagNames)} {
    }

    [[nodiscard]] const library::FilterChoices& choices() const;
    /// The games `filter` holds, each once, without the hidden ones.
    [[nodiscard]] std::size_t count(const library::GameFilter& filter) const;

  private:
    struct Counted {
        std::uint64_t at{};
        library::GameFilter filter;
        library::HiddenGames hidden;
        library::PlayerFolders folders;
        std::size_t games{};
    };

    const ListedLibrary& library_;
    const Preferences& preferences_;
    TagNames tagNames_;
    /// The library's change `choices_` was read at.
    mutable std::optional<std::uint64_t> readAt_;
    mutable library::FilterChoices choices_;
    mutable std::optional<Counted> counted_;
};

} // namespace opensu::app
