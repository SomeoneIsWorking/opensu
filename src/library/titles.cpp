#include "titles.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <optional>
#include <set>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

#include "game_builds.hpp"
#include "own_games.hpp"
#include "rom_systems.hpp"
#include "store_builds.hpp"

namespace opensu::library {
namespace {

bool isStore(Source source) noexcept {
    return source.info().store;
}

/// What holds at most one version of a game: its store, or a store on the openSU it is on;
/// empty for a source that may hold several.
std::string holderOf(const Game& game) {
    if (!game.versionOf.empty()) {
        return {};
    }
    if (isStore(game.source)) {
        return key(game.source);
    }
    if (game.source != Source::Remote) {
        return {};
    }
    const std::optional<Source> there = sourceOfKey(game.remote.source);
    return there && isStore(*there) ? "lan:" + game.hostId + ":" + game.remote.source
                                    : std::string{};
}

/// The Steam app `game` is; none for a port, which is the game it names.
std::optional<std::uint32_t> appOf(const Game& game) {
    return game.versionOf.empty() ? steamAppOf(game) : std::nullopt;
}

/// When `copy` was last played, as `TitleCopies` orders it; another openSU's never leads by
/// it.
std::optional<std::chrono::system_clock::time_point> playedAt(const Game& copy) {
    return copy.source == Source::Remote ? std::nullopt : copy.lastPlayed;
}

/// Where a version stands among its game's, before play history and its source; less is first.
std::tuple<bool, bool, bool, int> standing(const Game& game) {
    // A port with a name of its own shows that name on the tile only as the player's default.
    const int lead = !game.unavailable.empty() ? 2 : (game.portTitled ? 1 : 0);
    return {!game.versionDefault, !game.installed, game.source == Source::Remote, lead};
}

/// Whether `a` goes before `b` among one game's versions, play history aside.
bool before(const Game& a, const Game& b) {
    if (standing(a) != standing(b)) {
        return standing(a) < standing(b);
    }
    return a.source.info().versionPlace < b.source.info().versionPlace;
}

/// The games' versions as groups of indices into them, in the order their first members come.
class Grouping {
  public:
    explicit Grouping(const std::vector<Game>& games) : games_{games}, groupOf_(games.size()) {
    }

    [[nodiscard]] std::size_t groupOf(std::size_t game) const {
        return groupOf_[game];
    }
    [[nodiscard]] std::vector<std::vector<std::size_t>>& groups() noexcept {
        return groups_;
    }

    /// `game` as a group of its own.
    void alone(std::size_t game) {
        groupOf_[game] = groups_.size();
        groups_.push_back({game});
    }
    /// `game` into `group`.
    void into(std::size_t game, std::size_t group) {
        groupOf_[game] = group;
        groups_[group].push_back(game);
    }
    /// Whether `group` holds a version of `holder` already (`holderOf`).
    [[nodiscard]] bool holds(std::size_t group, const std::string& holder) const {
        return !holder.empty() && std::ranges::any_of(groups_[group], [&](std::size_t member) {
            return holderOf(games_[member]) == holder;
        });
    }
    /// Whether `group` holds a version of a Steam app other than `app`.
    [[nodiscard]] bool otherApp(std::size_t group, std::optional<std::uint32_t> app) const {
        return app && std::ranges::any_of(groups_[group], [&](std::size_t member) {
                   const std::optional<std::uint32_t> theirs = appOf(games_[member]);
                   return theirs && *theirs != *app;
               });
    }
    /// Whether two groups share a holder or are versions of two Steam apps, so they cannot be one
    /// game.
    [[nodiscard]] bool clash(std::size_t a, std::size_t b) const {
        return std::ranges::any_of(groups_[b], [&](std::size_t member) {
            return holds(a, holderOf(games_[member])) || otherApp(a, appOf(games_[member]));
        });
    }
    /// Moves `from`'s members into `to`; `from` is left empty.
    void merge(std::size_t from, std::size_t to) {
        if (from == to) {
            return;
        }
        for (const std::size_t member : groups_[from]) {
            into(member, to);
        }
        groups_[from].clear();
    }

  private:
    const std::vector<Game>& games_;
    std::vector<std::size_t> groupOf_;
    std::vector<std::vector<std::size_t>> groups_;
};

/// The title that says which game it is: a version's own name is not it.
const std::string& gameTitle(const Game& game) noexcept {
    return game.versionOf.empty() ? game.title : game.versionOf;
}

} // namespace

std::string titleKey(std::string_view title) {
    std::string key;
    for (const char c : title) {
        const auto byte = static_cast<unsigned char>(c);
        if (c == '&') {
            key += "and";
        } else if (byte < 0x80 && std::isalnum(byte) != 0) {
            key += static_cast<char>(std::tolower(byte));
        }
    }
    return key;
}

std::string titleWords(std::string_view title) {
    std::string words;
    bool broken = false;
    const auto add = [&](std::string_view part) {
        if (broken && !words.empty()) {
            words += ' ';
        }
        broken = false;
        words += part;
    };
    for (std::size_t at = 0; at < title.size(); ++at) {
        const auto byte = static_cast<unsigned char>(title[at]);
        if (byte < 0x80 && std::isalnum(byte) != 0) {
            const char lower = static_cast<char>(std::tolower(byte));
            add(std::string_view{&lower, 1});
        } else if (title[at] == '&') {
            broken = true;
            add("and");
            broken = true;
        } else if (title[at] == '\'') {
            continue;
        } else if (title.substr(at).starts_with("\xE2\x80\x99")) {
            at += 2;
        } else {
            broken = true;
        }
    }
    return words;
}

std::size_t subtitleAt(std::string_view title) {
    std::size_t first = std::string_view::npos;
    for (const std::string_view mark : {" - ", ": ", " \xE2\x80\x93 ", " \xE2\x80\x94 "}) {
        first = std::min(first, title.find(mark));
    }
    return first;
}

std::string baseKey(std::string_view title) {
    return titleKey(title.substr(0, subtitleAt(title)));
}

std::string choiceKey(const Game& game) {
    if (game.source != Source::Rom) {
        if (const std::string title = titleKey(gameTitle(game)); !title.empty()) {
            return "title:" + title;
        }
    }
    return "id:" + game.id;
}

std::string versionPlatform(const Game& game) {
    if (game.source == Source::Rom) {
        const roms::RomSystem* system = roms::systemByKey(game.sourceId);
        return system != nullptr ? std::string{system->label} : game.sourceId;
    }
    if (game.source == Source::Own) {
        if (!own::nativeOwn(game)) {
            return "Windows \xC2\xB7 Wine";
        }
        const std::string system{ownSystemName};
        return game.appImage ? system + " \xC2\xB7 AppImage" : system;
    }
    if (game.source == Source::Remote) {
        return game.remote.platform;
    }
    if (game.fromFumarole) {
        return "Steam \xC2\xB7 fumarole";
    }
    return std::string{label(game.source)};
}

namespace {

/// Whether `game`'s title may be a shortened name: one the player added, here or on another
/// openSU. A ROM's dump name, a store's listing and the game a port names are full titles.
bool mayBeShortened(const Game& game) {
    return game.versionOf.empty() &&
           (game.source == Source::Own ||
            (game.source == Source::Remote && game.remote.source == key(Source::Own)));
}

} // namespace

std::optional<std::chrono::system_clock::time_point>
lastPlayedOf(std::span<const Game* const> versions) {
    std::optional<std::chrono::system_clock::time_point> last;
    for (const Game* version : versions) {
        last = std::max(last, version->lastPlayed);
    }
    return last;
}

std::vector<Title> gameTitles(const std::vector<Game>& games) {
    // A game on an openSU that is not on the LAN cannot be played: it is no version of
    // anything.
    const auto reachable = [](const Game& game) {
        return game.source != Source::Remote || game.hostOnline;
    };
    Grouping grouping{games};
    // Same key: one game, but a store or an openSU holds one version of it.
    std::unordered_map<std::string, std::vector<std::size_t>> byKey;
    std::vector<std::string> keys(games.size());
    for (std::size_t at = 0; at < games.size(); ++at) {
        const Game& game = games[at];
        if (!reachable(game)) {
            continue;
        }
        keys[at] = titleKey(gameTitle(game));
        std::vector<std::size_t>& candidates = byKey[keys[at]];
        const std::string holder = holderOf(game);
        const std::optional<std::uint32_t> app = appOf(game);
        const auto found =
            keys[at].empty()
                ? candidates.end()
                : std::ranges::find_if(candidates, [&](std::size_t group) {
                      return !grouping.holds(group, holder) && !grouping.otherApp(group, app);
                  });
        if (found != candidates.end()) {
            grouping.into(at, *found);
            continue;
        }
        if (!keys[at].empty()) {
            candidates.push_back(grouping.groups().size());
        }
        grouping.alone(at);
    }
    // A title and the one subtitled title of its base: one game.
    std::unordered_map<std::string, std::set<std::string>> subtitled;
    for (std::size_t at = 0; at < games.size(); ++at) {
        if (!keys[at].empty()) {
            const std::string base = baseKey(gameTitle(games[at]));
            if (!base.empty() && base != keys[at]) {
                subtitled[base].insert(keys[at]);
            }
        }
    }
    for (const auto& [base, full] : subtitled) {
        const auto bare = byKey.find(base);
        if (full.size() != 1 || bare == byKey.end()) {
            continue;
        }
        const std::size_t to = byKey.at(*full.begin()).front();
        if (grouping.groups()[to].empty()) {
            continue;
        }
        for (const std::size_t group : bare->second) {
            const bool shortened =
                std::ranges::all_of(grouping.groups()[group], [&games](std::size_t member) {
                    return mayBeShortened(games[member]);
                });
            if (shortened && !grouping.clash(to, group)) {
                grouping.merge(group, to);
            }
        }
    }
    // One Steam app: one game, whatever the titles say.
    std::unordered_map<std::uint32_t, std::size_t> firstOfApp;
    for (std::size_t at = 0; at < games.size(); ++at) {
        const std::optional<std::uint32_t> app = appOf(games[at]);
        if (!app || !reachable(games[at])) {
            continue;
        }
        const auto [first, fresh] = firstOfApp.emplace(*app, at);
        const std::size_t from = grouping.groupOf(at);
        const std::size_t to = grouping.groupOf(first->second);
        if (!fresh && from != to && !grouping.clash(to, from)) {
            grouping.merge(from, to);
        }
    }
    std::vector<Title> titles;
    for (const std::vector<std::size_t>& group : grouping.groups()) {
        if (group.empty()) {
            continue;
        }
        Title title;
        for (const std::size_t member : group) {
            title.copies.push_back(&games[member]);
        }
        std::ranges::stable_sort(title.copies, [](const Game* a, const Game* b) {
            return before(*a, *b);
        });
        titles.push_back(std::move(title));
    }
    // Pointers into one vector order as the games do.
    std::ranges::stable_sort(titles, [](const Title& a, const Title& b) {
        return std::less<const Game*>{}(a.copies.front(), b.copies.front());
    });
    return titles;
}

std::vector<Game> copiesOf(const std::vector<Game>& games, const Game& game) {
    for (const Title& title : gameTitles(games)) {
        if (std::ranges::any_of(title.copies, [&game](const Game* copy) {
                return copy->id == game.id;
            })) {
            std::vector<Game> out;
            out.reserve(title.copies.size());
            for (const Game* copy : title.copies) {
                out.push_back(*copy);
            }
            return out;
        }
    }
    return {game};
}

void markCopies(std::vector<Game>& games) {
    std::unordered_set<std::string> several;
    for (const Title& title : gameTitles(games)) {
        if (std::ranges::count_if(title.copies, isStore, &Game::source) < 2) {
            continue;
        }
        for (const Game* copy : title.copies) {
            if (isStore(copy->source)) {
                several.insert(copy->id);
            }
        }
    }
    for (Game& game : games) {
        game.severalStores = several.contains(game.id);
    }
}

void shareTitleData(std::vector<Game>& games, const std::vector<KeptData>& kept) {
    std::vector<Title> titles = gameTitles(games);
    const auto storeCopies = [](const Title& title) {
        std::vector<const Game*> copies;
        std::ranges::copy_if(title.copies, std::back_inserter(copies), isStore, &Game::source);
        return copies;
    };
    // Same-titled games of one store are titles of their own: one with several stores goes first.
    std::ranges::stable_partition(titles, [&storeCopies](const Title& title) {
        return storeCopies(title).size() > 1;
    });
    std::unordered_map<std::string, std::string> shared;
    std::unordered_set<std::string> taken;
    for (const Title& title : titles) {
        std::vector<const Game*> copies = storeCopies(title);
        if (copies.empty()) {
            continue;
        }
        const std::string key = choiceKey(*copies.front());
        const bool held = std::ranges::any_of(kept, [&key](const KeptData& data) {
            return data.holds(key);
        });
        if (key.starts_with("id:") || (copies.size() < 2 && !held) || !taken.insert(key).second) {
            continue;
        }
        std::ranges::stable_sort(copies, [](const Game* a, const Game* b) {
            return a->lastPlayed > b->lastPlayed;
        });
        for (const KeptData& data : kept) {
            const auto from = std::ranges::find_if(copies, [&data](const Game* copy) {
                return data.holds(copy->id);
            });
            if (!data.holds(key) && from != copies.end()) {
                data.copy((*from)->id, key);
            }
        }
        for (const Game* copy : copies) {
            shared.emplace(copy->id, key);
        }
    }
    for (Game& game : games) {
        const auto found = shared.find(game.id);
        game.sharedId = found == shared.end() ? std::string{} : found->second;
    }
}

TitleCopies::TitleCopies(const std::vector<Game>& games) : titles_{gameTitles(games)} {
    for (std::size_t at = 0; at < titles_.size(); ++at) {
        for (const Game* copy : titles_[at].copies) {
            byGame_.emplace(copy->id, at);
        }
    }
}

const Title* TitleCopies::titleOf(const Game& game) const {
    const auto found = byGame_.find(game.id);
    return found == byGame_.end() ? nullptr : &titles_[found->second];
}

std::vector<const Game*> TitleCopies::ordered(const Game& game) const {
    const Title* title = titleOf(game);
    if (title == nullptr) {
        return {};
    }
    std::vector<const Game*> copies = title->copies;
    std::ranges::stable_sort(copies, [](const Game* a, const Game* b) {
        if (standing(*a) != standing(*b)) {
            return standing(*a) < standing(*b);
        }
        return playedAt(*a) > playedAt(*b);
    });
    return copies;
}

const Game* TitleCopies::top(const Game& game) const {
    const std::vector<const Game*> copies = ordered(game);
    return copies.empty() ? nullptr : copies.front();
}

bool TitleCopies::updatePending(const Game& game) const {
    return std::ranges::any_of(ordered(game), [](const Game* copy) {
        return copy->updateAvailable || (copy->otherBuild && copy->otherBuild->updateAvailable);
    });
}

std::vector<std::string> TitleCopies::hostsOf(const Game& game) const {
    std::vector<std::string> hosts;
    for (const Game* copy : ordered(game)) {
        if (copy->source == Source::Remote && copy->hostId != game.hostId &&
            std::ranges::find(hosts, copy->hostName) == hosts.end()) {
            hosts.push_back(copy->hostName);
        }
    }
    return hosts;
}

std::vector<Game> TitleCopies::offeredLeading(const Game& game) const {
    std::vector<Game> out = offered(game);
    std::ranges::stable_partition(out, [&game](const Game& copy) {
        return copy.id == game.id;
    });
    return out;
}

std::vector<Game> TitleCopies::offered(const Game& game) const {
    std::vector<Game> out;
    for (const Game* copy : ordered(game)) {
        std::ranges::move(buildsOf(*copy), std::back_inserter(out));
    }
    return out.size() < 2 ? std::vector<Game>{} : out;
}

} // namespace opensu::library
