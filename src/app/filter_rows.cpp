#include "filter_rows.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <utility>

namespace opensu::app {
namespace {

/// The values a row steps through and how each reads.
template <typename T> struct Offered {
    std::vector<T> values;
    std::vector<std::string> labels;

    void add(T value, std::string label) {
        values.push_back(std::move(value));
        labels.push_back(std::move(label));
    }
    [[nodiscard]] bool has(const T& value) const {
        return std::ranges::find(values, value) != values.end();
    }
    /// As a row's options, `now` chosen.
    [[nodiscard]] ui::Options at(const T& now) && {
        const auto chosen =
            static_cast<std::size_t>(std::ranges::find(values, now) - values.begin());
        return {.labels = std::move(labels), .chosen = chosen};
    }
};

Offered<library::Where> wheres() {
    Offered<library::Where> out;
    for (const library::Where where : library::allWheres) {
        out.add(where, std::string{library::label(where)});
    }
    return out;
}

/// All, the stores the library lists, and the one chosen when it lists that no more.
Offered<std::string> sources(const library::FilterChoices& choices, const std::string& chosen) {
    Offered<std::string> out;
    out.add({}, "All");
    for (const library::SourceChoice& each : choices.sources) {
        out.add(each.key, each.label);
    }
    if (!out.has(chosen)) {
        out.add(chosen, library::sourceName(chosen, choices));
    }
    return out;
}

/// Any, the tags the library carries, and the one chosen when it carries that no more.
Offered<std::uint32_t> tags(const library::FilterChoices& choices, std::uint32_t chosen) {
    Offered<std::uint32_t> out;
    out.add(0, "Any");
    for (const library::TagCount& each : choices.tags) {
        out.add(each.tag, std::format("{} ({})", each.name, each.games));
    }
    if (!out.has(chosen)) {
        out.add(chosen, library::tagName(chosen, choices));
    }
    return out;
}

} // namespace

std::vector<ui::SettingsRow> filterRows(const library::GameFilter& filter,
                                        const library::FilterChoices& choices, FilterOf of) {
    std::vector<ui::SettingsRow> rows;
    rows.push_back(
        ui::makeChoice(std::string{filterWhereId}, "Where", {}, wheres().at(filter.where)));
    rows.push_back(ui::makeChoice(std::string{filterSourceId}, "Store or console", {},
                                  sources(choices, filter.source).at(filter.source)));
    rows.push_back(ui::makeChoice(
        std::string{filterTagId}, "Tag",
        choices.tags.empty() ? "Steam's store tags come once the library is online" : "",
        tags(choices, filter.tag).at(filter.tag)));
    rows.push_back(
        ui::makeToggle(std::string{filterFavouritesId}, "Favourites only", {}, filter.favourites));
    if (of == FilterOf::Shelf) {
        rows.push_back(ui::makeToggle(std::string{filterHiddenId}, "Hidden games only",
                                      "Until " OPENSU_DISPLAY_NAME " closes", filter.hidden));
    }
    return rows;
}

bool stepFilter(library::GameFilter& filter, const library::FilterChoices& choices,
                std::string_view id, int step) {
    if (id == filterWhereId) {
        filter.where = ui::stepped(wheres().values, filter.where, step);
    } else if (id == filterSourceId) {
        filter.source = ui::stepped(sources(choices, filter.source).values, filter.source, step);
    } else if (id == filterTagId) {
        filter.tag = ui::stepped(tags(choices, filter.tag).values, filter.tag, step);
    } else if (id == filterFavouritesId) {
        filter.favourites = !filter.favourites;
    } else if (id == filterHiddenId) {
        filter.hidden = !filter.hidden;
    } else {
        return false;
    }
    return true;
}

} // namespace opensu::app
