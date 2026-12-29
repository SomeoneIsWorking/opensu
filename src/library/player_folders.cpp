#include "player_folders.hpp"

#include <algorithm>
#include <charconv>
#include <utility>

namespace opensu::library {
namespace {

constexpr std::string_view idPrefix = "f";

bool blank(std::string_view text) {
    return text.find_first_not_of(" \t\r\n") == std::string_view::npos;
}

/// The number in an id this class made, or 0.
unsigned numberOf(std::string_view id) {
    unsigned number = 0;
    if (id.starts_with(idPrefix)) {
        const std::string_view digits = id.substr(idPrefix.size());
        std::from_chars(digits.data(), digits.data() + digits.size(), number);
    }
    return number;
}

bool listed(const std::vector<std::string>& list, std::string_view item) {
    return std::ranges::find(list, item) != list.end();
}

PlayerFolder favourites() {
    return PlayerFolder{.id = std::string{favouritesId},
                        .name = std::string{favouritesName},
                        .icon = std::string{favouritesIcon},
                        .filter = {.favourites = true}};
}

} // namespace

PlayerFolders::PlayerFolders() : folders_{favourites()}, tabs_{std::string{favouritesId}} {
}

PlayerFolders::PlayerFolders(std::vector<PlayerFolder> folders,
                             std::optional<std::vector<std::string>> tabs)
    : folders_{std::move(folders)} {
    if (find(favouritesId) == nullptr) {
        folders_.insert(folders_.begin(), favourites());
    }
    for (PlayerFolder& folder : folders_) {
        if (builtIn(folder.id)) {
            const PlayerFolder made = favourites();
            folder.name = made.name;
            folder.parent.clear();
            folder.filter = made.filter;
        }
    }
    for (PlayerFolder& folder : folders_) {
        if (!folder.parent.empty() &&
            (find(folder.parent) == nullptr || within(folder.parent, folder.id))) {
            folder.parent.clear();
        }
    }
    tabs_ = tabs ? std::move(*tabs) : std::vector<std::string>{std::string{favouritesId}};
    std::erase_if(tabs_, [this](const std::string& id) {
        return find(id) == nullptr;
    });
}

const PlayerFolder* PlayerFolders::find(std::string_view id) const {
    const auto found = std::ranges::find(folders_, id, &PlayerFolder::id);
    return found == folders_.end() ? nullptr : &*found;
}

PlayerFolder* PlayerFolders::edit(std::string_view id) {
    const auto found = std::ranges::find(folders_, id, &PlayerFolder::id);
    return found == folders_.end() ? nullptr : &*found;
}

bool PlayerFolders::within(std::string_view id, std::string_view ancestor) const {
    // Bounded by the folder count, so a damaged file's loop cannot hang it.
    std::string_view at = id;
    for (std::size_t step = 0; step <= folders_.size() && !at.empty(); ++step) {
        if (at == ancestor) {
            return true;
        }
        const PlayerFolder* folder = find(at);
        at = folder == nullptr ? std::string_view{} : std::string_view{folder->parent};
    }
    return false;
}

std::optional<std::string> PlayerFolders::create(std::string_view name, std::string_view parent,
                                                 const GameFilter& filter) {
    if (blank(name) || (!parent.empty() && find(parent) == nullptr)) {
        return std::nullopt;
    }
    unsigned last = 0;
    for (const PlayerFolder& folder : folders_) {
        last = std::max(last, numberOf(folder.id));
    }
    folders_.push_back(PlayerFolder{.id = std::string{idPrefix} + std::to_string(last + 1),
                                    .name = std::string{name},
                                    .parent = std::string{parent},
                                    .filter = filter});
    folders_.back().filter.hidden = false;
    return folders_.back().id;
}

const PlayerFolder* PlayerFolders::filledBy(const GameFilter& filter) const {
    const auto found = std::ranges::find(folders_, filter, &PlayerFolder::filter);
    return !filter.choosesGames() || found == folders_.end() ? nullptr : &*found;
}

bool PlayerFolders::setFilter(std::string_view id, const GameFilter& filter) {
    PlayerFolder* folder = edit(id);
    if (folder == nullptr || builtIn(id)) {
        return false;
    }
    folder->filter = filter;
    folder->filter.hidden = false;
    return true;
}

bool PlayerFolders::rename(std::string_view id, std::string_view name) {
    PlayerFolder* folder = edit(id);
    if (folder == nullptr || builtIn(id) || blank(name)) {
        return false;
    }
    folder->name = name;
    return true;
}

bool PlayerFolders::setIcon(std::string_view id, std::string_view icon) {
    PlayerFolder* folder = edit(id);
    if (folder == nullptr || icon.empty()) {
        return false;
    }
    folder->icon = icon;
    return true;
}

bool PlayerFolders::setParent(std::string_view id, std::string_view parent) {
    PlayerFolder* folder = edit(id);
    if (folder == nullptr || builtIn(id) ||
        (!parent.empty() && (find(parent) == nullptr || within(parent, id)))) {
        return false;
    }
    folder->parent = parent;
    return true;
}

bool PlayerFolders::remove(std::string_view id) {
    const auto found = std::ranges::find(folders_, id, &PlayerFolder::id);
    if (found == folders_.end() || builtIn(id)) {
        return false;
    }
    const std::string parent = found->parent;
    const std::string gone = found->id;
    folders_.erase(found);
    std::erase(tabs_, gone);
    for (PlayerFolder& folder : folders_) {
        if (folder.parent == gone) {
            folder.parent = parent;
        }
    }
    return true;
}

bool PlayerFolders::holds(std::string_view id, const GameSlot& game) const {
    const PlayerFolder* folder = find(id);
    if (folder == nullptr || game.key.empty()) {
        return false;
    }
    if (listed(folder->games, game.key)) {
        return true;
    }
    const GameFilter& filter = folder->filter;
    if (!filter.choosesGames() || listed(folder->removed, game.key)) {
        return false;
    }
    const bool favourite =
        filter.favourites && !builtIn(id) ? holds(favouritesId, game) : game.facts.favourite;
    return filter.holds(game.facts, favourite);
}

bool PlayerFolders::add(std::string_view id, const GameSlot& game) {
    PlayerFolder* folder = edit(id);
    if (folder == nullptr || holds(id, game)) {
        return false;
    }
    std::erase(folder->removed, game.key);
    if (!holds(id, game)) {
        folder->games.push_back(game.key);
    }
    return true;
}

bool PlayerFolders::take(std::string_view id, const GameSlot& game) {
    PlayerFolder* folder = edit(id);
    if (folder == nullptr || !holds(id, game)) {
        return false;
    }
    std::erase(folder->games, game.key);
    if (holds(id, game)) {
        folder->removed.push_back(game.key);
    }
    return true;
}

std::vector<const PlayerFolder*> PlayerFolders::foldersOf(const GameSlot& game) const {
    std::vector<const PlayerFolder*> out;
    for (const PlayerFolder& folder : folders_) {
        if (holds(folder.id, game)) {
            out.push_back(&folder);
        }
    }
    return out;
}

std::vector<const PlayerFolder*> PlayerFolders::children(std::string_view parent) const {
    std::vector<const PlayerFolder*> out;
    for (const PlayerFolder& folder : folders_) {
        if (folder.parent == parent) {
            out.push_back(&folder);
        }
    }
    return out;
}

std::vector<std::string> PlayerFolders::lineage(std::string_view id) const {
    std::vector<std::string> out;
    const PlayerFolder* folder = find(id);
    while (folder != nullptr && out.size() <= folders_.size()) {
        out.push_back(folder->id);
        folder = folder->parent.empty() ? nullptr : find(folder->parent);
    }
    return out;
}

std::string PlayerFolders::path(std::string_view id) const {
    const std::vector<std::string> ids = lineage(id);
    std::string out;
    for (auto at = ids.rbegin(); at != ids.rend(); ++at) {
        out += (out.empty() ? "" : " / ") + find(*at)->name;
    }
    return out;
}

bool PlayerFolders::isTab(std::string_view id) const {
    return listed(tabs_, id);
}

bool PlayerFolders::pin(std::string_view id) {
    if (find(id) == nullptr || isTab(id)) {
        return false;
    }
    tabs_.emplace_back(id);
    return true;
}

bool PlayerFolders::unpin(std::string_view id) {
    return std::erase(tabs_, id) > 0;
}

} // namespace opensu::library
