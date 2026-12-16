// search_scope — what a search card lists and over what: a result line, and a menu searched alone
// (Settings, a game's settings) with what it finds and how a result opens.
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace opensu::app {

/// A line of the results: a title and what it is; a Settings category or row names where it is.
struct SearchResult {
    std::string title;
    std::string detail;
    /// Set for a Settings category or row: the category, and the row (empty for the category).
    bool setting{false};
    std::string category{};
    std::string row{};
    /// The pages from the category down to the row's (`SettingHit::pages`).
    std::vector<std::string> pages{};

    bool operator==(const SearchResult&) const = default;
};

/// A search over one menu instead of the shelf: what the field says while empty, what it finds
/// and how a result opens.
struct SearchScope {
    std::string placeholder;
    std::function<std::vector<SearchResult>(const std::string& text)> find;
    std::function<void(const SearchResult& picked)> open;
};

/// Opens the search card on a scope.
using OpenSearch = std::function<void(SearchScope scope)>;

} // namespace opensu::app
