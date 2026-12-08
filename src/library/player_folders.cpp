#include "player_folders.hpp"

#include <algorithm>
#include <charconv>
#include <utility>

namespace paintedwall::library {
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

} // namespace

PlayerFolders::PlayerFolders(std::vector<PlayerFolder> folders) : folders_{std::move(folders)} {
    for (PlayerFolder& folder : folders_) {
        if (!folder.parent.empty() &&
            (find(folder.parent) == nullptr || within(folder.parent, folder.id))) {
            folder.parent.clear();
        }
    }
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

std::optional<std::string> PlayerFolders::create(std::string_view name, std::string_view parent) {
    if (blank(name) || (!parent.empty() && find(parent) == nullptr)) {
        return std::nullopt;
    }
    unsigned last = 0;
    for (const PlayerFolder& folder : folders_) {
        last = std::max(last, numberOf(folder.id));
    }
    PlayerFolder made{.id = std::string{idPrefix} + std::to_string(last + 1),
                      .name = std::string{name},
                      .parent = std::string{parent}};
    folders_.push_back(std::move(made));
    return folders_.back().id;
}

bool PlayerFolders::rename(std::string_view id, std::string_view name) {
    PlayerFolder* folder = edit(id);
    if (folder == nullptr || blank(name)) {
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
    if (folder == nullptr || (!parent.empty() && (find(parent) == nullptr || within(parent, id)))) {
        return false;
    }
    folder->parent = parent;
    return true;
}

bool PlayerFolders::remove(std::string_view id) {
    const auto found = std::ranges::find(folders_, id, &PlayerFolder::id);
    if (found == folders_.end()) {
        return false;
    }
    const std::string parent = found->parent;
    const std::string gone = found->id;
    folders_.erase(found);
    for (PlayerFolder& folder : folders_) {
        if (folder.parent == gone) {
            folder.parent = parent;
        }
    }
    return true;
}

bool PlayerFolders::add(std::string_view id, std::string_view game) {
    PlayerFolder* folder = edit(id);
    if (folder == nullptr || game.empty() ||
        std::ranges::find(folder->games, game) != folder->games.end()) {
        return false;
    }
    folder->games.emplace_back(game);
    return true;
}

bool PlayerFolders::take(std::string_view id, std::string_view game) {
    PlayerFolder* folder = edit(id);
    if (folder == nullptr) {
        return false;
    }
    return std::erase(folder->games, game) > 0;
}

bool PlayerFolders::holds(std::string_view id, std::string_view game) const {
    const PlayerFolder* folder = find(id);
    return folder != nullptr && std::ranges::find(folder->games, game) != folder->games.end();
}

std::vector<const PlayerFolder*> PlayerFolders::foldersOf(std::string_view game) const {
    std::vector<const PlayerFolder*> out;
    for (const PlayerFolder& folder : folders_) {
        if (std::ranges::find(folder.games, game) != folder.games.end()) {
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

} // namespace paintedwall::library
