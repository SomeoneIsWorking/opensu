#include "shelf.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <map>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "own_games.hpp"
#include "rom_systems.hpp"
#include "store_builds.hpp"
#include "titles.hpp"

namespace opensu::library {
namespace {

/// The launchers another openSU has, in the order they sit in.
constexpr std::array<Source, 4> launcherOrder{Source::Steam, Source::Epic, Source::Gog,
                                              Source::Own};

bool isRomOf(const Game& game, std::string_view system) {
    return game.source == Source::Rom && game.sourceId == system;
}

/// The launcher another openSU keeps a game it lists in there, inside that openSU's launcher
/// here: a store's or its own games'; nothing for a ROM, which is its console's.
std::optional<Launcher> hostLauncherOf(const Game& game) {
    if (game.source != Source::Remote) {
        return std::nullopt;
    }
    for (const Source source : launcherOrder) {
        if (game.remote.source != key(source)) {
            continue;
        }
        Launcher out{.source = source,
                     .hostId = game.hostId,
                     .hostName = game.hostName,
                     .online = game.hostOnline};
        if (source == Source::Own) {
            out.wine = game.remote.platform.starts_with("Windows");
            if (!out.wine) {
                // "Linux · AppImage" is a Linux program too.
                const std::string_view platform = game.remote.platform;
                out.label = std::string{platform.substr(0, platform.find(" \xC2\xB7 "))};
            }
        }
        return out;
    }
    return std::nullopt;
}

/// The key of the console another openSU names `label`: its system's here when this openSU knows
/// it, else the name itself.
std::string consoleKeyOf(std::string_view label) {
    const auto known = std::ranges::find(roms::romSystems(), label, &roms::RomSystem::label);
    return known == roms::romSystems().end() ? std::string{label} : std::string{known->key};
}

bool holds(const Launcher& launcher, const Game& game) {
    if (launcher.source != Source::Remote && !launcher.hostId.empty()) {
        const std::optional<Launcher> there = hostLauncherOf(game);
        return there && there->hostId == launcher.hostId && there->source == launcher.source &&
               there->wine == launcher.wine;
    }
    const Launcher of = launcherOf(game);
    return of.source == launcher.source && of.wine == launcher.wine &&
           (launcher.source != Source::Remote || game.hostId == launcher.hostId);
}

/// One launcher per openSU on the LAN with games listed, in the order their games come.
std::vector<Launcher> hostLaunchers(const std::vector<Game>& games, bool ready) {
    std::vector<Launcher> hosts;
    for (const Game& game : games) {
        if (game.source != Source::Remote) {
            continue;
        }
        const std::string playing = runsOnItsHost(game) ? game.title : std::string{};
        const auto known = std::ranges::find(hosts, game.hostId, &Launcher::hostId);
        if (known != hosts.end()) {
            ++known->games;
            if (!playing.empty()) {
                known->playing = playing;
            }
            continue;
        }
        hosts.push_back(Launcher{.source = Source::Remote,
                                 .games = 1,
                                 .ready = ready,
                                 .loading = false,
                                 .hostId = game.hostId,
                                 .hostName = game.hostName,
                                 .online = game.hostOnline,
                                 .playing = playing});
    }
    std::ranges::sort(hosts, [](const Launcher& a, const Launcher& b) {
        return std::tie(a.hostName, a.hostId) < std::tie(b.hostName, b.hostId);
    });
    return hosts;
}

/// The stores of `title`, in the order their icons are drawn in.
std::vector<Source> storesOf(const Title& title) {
    std::vector<Source> stores;
    for (const Game* copy : title.copies) {
        if (copy->source.info().store && std::ranges::find(stores, copy->source) == stores.end()) {
            stores.push_back(copy->source);
        }
    }
    std::ranges::sort(stores, {}, [](Source source) {
        return std::pair{source.info().versionPlace, source};
    });
    return stores;
}

/// The sources with a launcher in Library, in the order they sit in, as the top bar's badges do.
std::vector<Source> launcherSources(const std::vector<SourceStatus>& sources) {
    std::vector<Source> launchers;
    for (const SourceStatus& status : sources) {
        if (status.source.info().store || status.source == Source::Own) {
            launchers.push_back(status.source);
        }
    }
    std::ranges::sort(launchers);
    return launchers;
}

/// `copy` as an entry standing for `title` across stores, listing the stores it is owned in.
Game entry(const Title& title, const Game& copy) {
    Game out = copy;
    out.ownedIn = storesOf(title);
    return out;
}

/// What a game of `versions` (preferred first) is kept under in `HomeChoices`, its first version
/// that is no ROM or else its preferred, so a change of default keeps it; and whether it is on Home
/// by default, as any of its versions is.
std::pair<std::string, bool> homeSlot(std::span<const Game* const> versions) {
    const auto named = std::ranges::find_if(versions, [](const Game* version) {
        return version->source != Source::Rom;
    });
    const bool byDefault = std::ranges::any_of(versions, [](const Game* version) {
        return onHomeByDefault(*version);
    });
    return {choiceKey(**(named == versions.end() ? versions.begin() : named)), byDefault};
}

/// Whether another openSU has a game of `versions` on its Home, which this Home then shows after
/// that openSU's launcher (`appendPairedHomes`) until the player takes it off here.
bool onPairedHome(std::span<const Game* const> versions) {
    return std::ranges::any_of(versions, [](const Game* version) {
        return version->source == Source::Remote && version->remote.home.has_value();
    });
}

/// What `item` is kept under in `HomeChoices`, and whether it is on Home by default: a game also
/// when another openSU's Home shows it here.
std::optional<std::pair<std::string, bool>> homeSlotOf(const std::vector<Game>& games,
                                                       const ShelfItem& item) {
    if (const auto* game = std::get_if<Game>(&item)) {
        const std::vector<Game> copies = copiesOf(games, *game);
        std::vector<const Game*> versions;
        versions.reserve(copies.size());
        for (const Game& copy : copies) {
            versions.push_back(&copy);
        }
        auto [key, byDefault] = homeSlot(versions);
        return std::pair{std::move(key), byDefault || onPairedHome(versions)};
    }
    if (const auto* console = std::get_if<Console>(&item)) {
        return std::pair{HomeChoices::consoleKey(console->system), consoleOnHomeByDefault};
    }
    if (const auto* launcher = std::get_if<Launcher>(&item)) {
        return std::pair{key(Folder{*launcher}), libraryOnHomeByDefault};
    }
    if (const auto* folder = std::get_if<FolderTile>(&item)) {
        return std::pair{key(Folder{*folder}), libraryOnHomeByDefault};
    }
    return std::nullopt;
}

/// The folder keys `game` is listed under: its store or console, and before that the device it is
/// on when that is another openSU's.
std::vector<std::string> sourceKeysOf(const Game& game) {
    if (game.source == Source::Rom) {
        return {game.sourceId};
    }
    Launcher launcher = launcherOf(game);
    launcher.hostId = game.hostId;
    std::vector<std::string> keys{key(Folder{launcher})};
    if (const std::optional<Launcher> there = hostLauncherOf(game)) {
        // Another OS's own programs have no launcher here.
        if (there->label.empty() || there->label == ownSystemName) {
            keys.push_back(key(Folder{Launcher{.source = there->source, .wine = there->wine}}));
        }
    } else if (game.source == Source::Remote && game.remote.source == key(Source::Rom)) {
        keys.push_back(consoleKeyOf(game.remote.platform));
    }
    return keys;
}

/// A game of `versions` (preferred first) as the folders see it: the key `homeSlot` keeps it
/// under, and what a filter reads of the versions.
GameSlot slotOf(std::span<const Game* const> versions) {
    GameSlot slot{.key = homeSlot(versions).first};
    slot.facts.versions.reserve(versions.size());
    for (const Game* version : versions) {
        slot.facts.versions.push_back(VersionFacts{.sources = sourceKeysOf(*version),
                                                   .installed = version->installed,
                                                   .here = version->source != Source::Remote});
        slot.facts.favourite = slot.facts.favourite || version->favourite;
        slot.facts.tags.insert(slot.facts.tags.end(), version->tags.begin(), version->tags.end());
    }
    return slot;
}

/// Each title of the library with how the folders see it.
struct Slotted {
    GameSlot slot;
    const Title* title;
};

std::vector<Slotted> slotted(const std::vector<Title>& titles) {
    std::vector<Slotted> out;
    out.reserve(titles.size());
    for (const Title& title : titles) {
        out.push_back(Slotted{slotOf(title.copies), &title});
    }
    return out;
}

FolderTile tileOf(const PlayerFolder& folder, const PlayerFolders& folders,
                  const std::vector<Slotted>& present) {
    return FolderTile{.id = folder.id,
                      .name = folder.name,
                      .icon = folder.icon,
                      .folders = folders.children(folder.id).size(),
                      .games = static_cast<std::size_t>(
                          std::ranges::count_if(present,
                                                [&](const Slotted& each) {
                                                    return folders.holds(folder.id, each.slot);
                                                })),
                      .tab = folders.isTab(folder.id),
                      .builtIn = PlayerFolders::builtIn(folder.id),
                      .filled = folder.filter.choosesGames()};
}

std::size_t countOf(const std::vector<Game>& games, const Launcher& launcher) {
    return static_cast<std::size_t>(std::ranges::count_if(games, [&launcher](const Game& game) {
        return holds(launcher, game);
    }));
}

} // namespace

std::optional<Folder> folderOf(const ShelfItem& item) {
    if (const auto* console = std::get_if<Console>(&item)) {
        return *console;
    }
    if (const auto* launcher = std::get_if<Launcher>(&item)) {
        return *launcher;
    }
    if (const auto* folder = std::get_if<FolderTile>(&item)) {
        return *folder;
    }
    return std::nullopt;
}

std::string key(const Folder& folder) {
    struct Visitor {
        std::string operator()(const Console& console) const {
            return console.hostId.empty() ? console.system : console.system + ":" + console.hostId;
        }
        std::string operator()(const Launcher& launcher) const {
            std::string store = "launcher:" + library::key(launcher.source);
            if (launcher.source == Source::Own) {
                store += launcher.wine ? ":windows" : ":native";
            }
            return launcher.hostId.empty() ? store : store + ":" + launcher.hostId;
        }
        std::string operator()(const FolderTile& folder) const {
            return "folder:" + folder.id;
        }
    };
    return std::visit(Visitor{}, folder);
}

std::string name(const Folder& folder) {
    struct Visitor {
        std::string operator()(const Console& console) const {
            return console.label;
        }
        std::string operator()(const Launcher& launcher) const {
            if (!launcher.label.empty()) {
                return launcher.label;
            }
            if (launcher.source == Source::Own) {
                return std::string{launcher.wine ? "Windows" : ownSystemName};
            }
            return launcher.source == Source::Remote ? launcher.hostName
                                                     : std::string{label(launcher.source)};
        }
        std::string operator()(const FolderTile& folder) const {
            return folder.name;
        }
    };
    return std::visit(Visitor{}, folder);
}

Launcher launcherOf(const Game& game) {
    return Launcher{.source = game.source,
                    .wine = game.source == Source::Own && !own::nativeOwn(game)};
}

GameSlot gameSlot(const std::vector<Game>& games, const Game& game) {
    const std::vector<Game> copies = copiesOf(games, game);
    std::vector<const Game*> versions;
    versions.reserve(copies.size());
    for (const Game& copy : copies) {
        versions.push_back(&copy);
    }
    return slotOf(versions);
}

GameSlot gameSlot(std::span<const Game* const> versions) {
    return slotOf(versions);
}

std::vector<TagCount> tagCounts(const std::vector<Game>& games,
                                const std::map<std::uint32_t, std::string>& names) {
    std::map<std::uint32_t, std::size_t> carried;
    for (const Title& title : gameTitles(games)) {
        std::set<std::uint32_t> tags;
        for (const Game* copy : title.copies) {
            tags.insert(copy->tags.begin(), copy->tags.end());
        }
        for (const std::uint32_t tag : tags) {
            ++carried[tag];
        }
    }
    std::vector<TagCount> out;
    for (const auto& [tag, count] : carried) {
        if (const auto named = names.find(tag); named != names.end()) {
            out.push_back(TagCount{.tag = tag, .name = named->second, .games = count});
        }
    }
    std::ranges::sort(out, [](const TagCount& a, const TagCount& b) {
        return a.games != b.games ? a.games > b.games : a.name < b.name;
    });
    return out;
}

std::vector<FolderTile> folderTiles(const std::vector<Game>& games, const PlayerFolders& folders,
                                    std::string_view parent) {
    const std::vector<const PlayerFolder*> inside = folders.children(parent);
    std::vector<FolderTile> out;
    if (inside.empty()) {
        return out;
    }
    const std::vector<Title> titles = gameTitles(games);
    const std::vector<Slotted> present = slotted(titles);
    out.reserve(inside.size());
    for (const PlayerFolder* folder : inside) {
        out.push_back(tileOf(*folder, folders, present));
    }
    return out;
}

std::vector<FolderTile> everyFolderTile(const std::vector<Game>& games,
                                        const PlayerFolders& folders) {
    std::vector<FolderTile> out;
    if (folders.all().empty()) {
        return out;
    }
    const std::vector<Title> titles = gameTitles(games);
    const std::vector<Slotted> present = slotted(titles);
    for (const PlayerFolder& folder : folders.all()) {
        out.push_back(tileOf(folder, folders, present));
    }
    return out;
}

std::vector<Console> consoles(const std::vector<Game>& games) {
    std::vector<Console> out;
    for (const roms::RomSystem& system : roms::romSystems()) {
        const auto count =
            static_cast<std::size_t>(std::ranges::count_if(games, [&system](const Game& game) {
                return isRomOf(game, system.key);
            }));
        if (count > 0) {
            out.push_back(Console{std::string{system.key}, std::string{system.label}, count});
        }
    }
    return out;
}

namespace {

/// The games on this Home, in its order, each as its title.
std::vector<const Title*> homeTitles(const std::vector<Game>& games,
                                     const std::vector<Title>& titles, const HomeChoices& choices) {
    std::unordered_map<const Game*, const Title*> preferredOf;
    for (const Title& title : titles) {
        preferredOf.emplace(title.copies.front(), &title);
    }
    std::vector<const Title*> home;
    for (const Game& game : games) {
        const auto title = preferredOf.find(&game);
        if (title == preferredOf.end()) {
            continue;
        }
        if (const auto [key, byDefault] = homeSlot(title->second->copies);
            choices.holds(key, byDefault)) {
            home.push_back(title->second);
        }
    }
    return home;
}

/// Each paired openSU's Home after this one's: its launcher, unless the player put it on Home
/// already, then the games on its Home in its order, as their titles, leaving out the titles in
/// `shown` and those the player took off this Home in `choices`.
void appendPairedHomes(std::vector<ShelfItem>& shelf, const std::vector<Game>& games,
                       const std::vector<Title>& titles, const std::vector<SourceStatus>& sources,
                       const HomeChoices& choices, std::unordered_set<const Title*> shown) {
    const auto onHome = [&shelf](const Launcher& host) {
        return std::ranges::any_of(shelf, [&host](const ShelfItem& item) {
            const auto* launcher = std::get_if<Launcher>(&item);
            return launcher != nullptr && launcher->hostId == host.hostId &&
                   launcher->source == Source::Remote;
        });
    };
    const auto lan = std::ranges::find(sources, Source::Remote, &SourceStatus::source);
    if (lan == sources.end()) {
        return;
    }
    std::unordered_map<const Game*, const Title*> titleOf;
    for (const Title& title : titles) {
        for (const Game* copy : title.copies) {
            titleOf.emplace(copy, &title);
        }
    }
    for (Launcher& host : hostLaunchers(games, lan->availability == Availability::Ready)) {
        std::vector<const Game*> listed;
        for (const Game& game : games) {
            if (game.source == Source::Remote && game.hostId == host.hostId && game.remote.home) {
                listed.push_back(&game);
            }
        }
        std::ranges::stable_sort(listed, {}, [](const Game* game) {
            return *game->remote.home;
        });
        std::vector<ShelfItem> section;
        for (const Game* game : listed) {
            const auto title = titleOf.find(game);
            if (title == titleOf.end() ||
                !choices.holds(homeSlot(title->second->copies).first, true)) {
                continue;
            }
            if (shown.insert(title->second).second) {
                section.emplace_back(entry(*title->second, *title->second->copies.front()));
            }
        }
        if (!section.empty()) {
            if (!onHome(host)) {
                shelf.emplace_back(std::move(host));
            }
            std::ranges::move(section, std::back_inserter(shelf));
        }
    }
}

} // namespace

std::vector<std::string> homeGameIds(const std::vector<Game>& games, const HomeChoices& choices) {
    std::vector<std::string> ids;
    const std::vector<Title> titles = gameTitles(games);
    for (const Title* title : homeTitles(games, titles, choices)) {
        // Its version here: another openSU's is that one's to list.
        const auto here = std::ranges::find_if(title->copies, [](const Game* copy) {
            return copy->source != Source::Remote;
        });
        if (here != title->copies.end()) {
            ids.push_back((*here)->id);
        }
    }
    return ids;
}

const Game* playingOn(const std::vector<Game>& games, std::string_view hostId) {
    const auto found = std::ranges::find_if(games, [hostId](const Game& game) {
        return game.hostId == hostId && runsOnItsHost(game) && !game.seats.suspended;
    });
    return found == games.end() ? nullptr : &*found;
}

bool anyLoading(const std::vector<SourceStatus>& sources) {
    return std::ranges::any_of(sources, [](const SourceStatus& status) {
        return status.availability == Availability::Loading;
    });
}

std::vector<ShelfItem> homeShelf(const std::vector<Game>& games,
                                 const std::vector<SourceStatus>& sources,
                                 const std::vector<AddTile>& adds, const HomeChoices& choices,
                                 const PlayerFolders& folders) {
    std::vector<ShelfItem> shelf;
    for (FolderTile& folder : everyFolderTile(games, folders)) {
        if (choices.holds(key(Folder{folder}), libraryOnHomeByDefault)) {
            shelf.emplace_back(std::move(folder));
        }
    }
    for (ShelfItem& item : libraryShelf(games, sources, {}, PlayerFolders{})) {
        if (const auto slot = homeSlotOf(games, item);
            slot && choices.holds(slot->first, slot->second)) {
            shelf.push_back(std::move(item));
        }
    }
    const std::vector<Title> titles = gameTitles(games);
    const std::vector<const Title*> home = homeTitles(games, titles, choices);
    for (const Title* title : home) {
        shelf.emplace_back(entry(*title, *title->copies.front()));
    }
    if (shelf.empty() && !anyLoading(sources)) {
        shelf.assign(adds.begin(), adds.end());
    }
    appendPairedHomes(shelf, games, titles, sources, choices, {home.begin(), home.end()});
    return shelf;
}

std::optional<bool> onHome(const std::vector<Game>& games, const ShelfItem& item,
                           const HomeChoices& choices) {
    const auto slot = homeSlotOf(games, item);
    if (!slot) {
        return std::nullopt;
    }
    return choices.holds(slot->first, slot->second);
}

void setOnHome(const std::vector<Game>& games, const ShelfItem& item, bool on,
               HomeChoices& choices) {
    if (const auto slot = homeSlotOf(games, item)) {
        choices.set(slot->first, slot->second, on);
    }
}

std::vector<ShelfItem> libraryShelf(const std::vector<Game>& games,
                                    const std::vector<SourceStatus>& sources,
                                    const std::vector<AddTile>& adds,
                                    const PlayerFolders& folders) {
    std::vector<ShelfItem> shelf;
    for (FolderTile& folder : folderTiles(games, folders, {})) {
        shelf.emplace_back(std::move(folder));
    }
    for (const Source source : launcherSources(sources)) {
        const auto status = std::ranges::find(sources, source, &SourceStatus::source);
        // A store that needs the player first is offered on the Add page, not shown as added.
        if (status == sources.end() || status->availability == Availability::Absent ||
            status->availability == Availability::Attention) {
            continue;
        }
        const bool ready = status->availability == Availability::Ready;
        const bool loading = status->availability == Availability::Loading;
        if (source != Source::Own) {
            const Launcher store{source, 0, ready, loading};
            shelf.emplace_back(Launcher{source, countOf(games, store), ready, loading});
            continue;
        }
        for (const bool wine : {false, true}) {
            Launcher own{.source = source, .ready = ready, .loading = loading, .wine = wine};
            own.games = countOf(games, own);
            if (own.games > 0) {
                shelf.emplace_back(std::move(own));
            }
        }
    }
    if (const auto lan = std::ranges::find(sources, Source::Remote, &SourceStatus::source);
        lan != sources.end()) {
        for (Launcher& host : hostLaunchers(games, lan->availability == Availability::Ready)) {
            shelf.emplace_back(std::move(host));
        }
    }
    if (std::ranges::any_of(shelf, [](const ShelfItem& item) {
            const auto* launcher = std::get_if<Launcher>(&item);
            return launcher != nullptr && launcher->source != Source::Own &&
                   launcher->source != Source::Remote;
        })) {
        shelf.emplace_back(Place{PlaceKind::Giveaways});
    }
    if (std::ranges::any_of(sources, &SourceStatus::friends)) {
        shelf.emplace_back(Place{PlaceKind::Friends});
    }
    for (Console& console : consoles(games)) {
        shelf.emplace_back(std::move(console));
    }
    shelf.insert(shelf.end(), adds.begin(), adds.end());
    return shelf;
}

std::string_view Place::name() const noexcept {
    return kind == PlaceKind::Friends ? "Friends" : "Giveaways";
}

std::string_view Place::key() const noexcept {
    return kind == PlaceKind::Friends ? "friends" : "giveaways";
}

std::string_view Place::caption() const noexcept {
    return kind == PlaceKind::Friends ? "On Steam" : "Free to keep";
}

std::vector<ShelfItem> consoleShelf(const std::vector<Game>& games, const Console& console) {
    std::vector<ShelfItem> shelf;
    for (const Game& game : games) {
        const bool held = console.hostId.empty()
                              ? isRomOf(game, console.system)
                              : game.source == Source::Remote && game.hostId == console.hostId &&
                                    game.remote.source == key(Source::Rom) &&
                                    consoleKeyOf(game.remote.platform) == console.system;
        if (held) {
            shelf.emplace_back(game);
        }
    }
    return shelf;
}

bool withinHost(const ShelfItem& item) {
    if (const auto* launcher = std::get_if<Launcher>(&item)) {
        return launcher->source != Source::Remote && !launcher->hostId.empty();
    }
    const auto* console = std::get_if<Console>(&item);
    return console != nullptr && !console->hostId.empty();
}

namespace {

/// Another openSU's library inside its launcher, laid out as this Library is: its stores and own
/// games in the launchers' order, then its consoles by name, then any game of neither. Each counts
/// its games once, however many ways there are to launch one.
std::vector<ShelfItem> hostShelf(const std::vector<Game>& games, const Launcher& host) {
    std::vector<std::pair<Launcher, std::set<std::string>>> launchers;
    std::vector<std::pair<Console, std::set<std::string>>> consoles;
    std::vector<ShelfItem> loose;
    for (const Game& game : games) {
        if (game.source != Source::Remote || game.hostId != host.hostId) {
            continue;
        }
        if (std::optional<Launcher> there = hostLauncherOf(game)) {
            auto known = std::ranges::find_if(launchers, [&there](const auto& each) {
                return each.first.source == there->source && each.first.wine == there->wine;
            });
            if (known == launchers.end()) {
                there->ready = host.ready;
                launchers.emplace_back(std::move(*there), std::set<std::string>{});
                known = std::prev(launchers.end());
            }
            known->second.insert(game.sourceId);
        } else if (game.remote.source == key(Source::Rom)) {
            const std::string system = consoleKeyOf(game.remote.platform);
            auto known = std::ranges::find(consoles, system, [](const auto& each) {
                return each.first.system;
            });
            if (known == consoles.end()) {
                consoles.emplace_back(
                    Console{.system = system, .label = game.remote.platform, .hostId = host.hostId},
                    std::set<std::string>{});
                known = std::prev(consoles.end());
            }
            known->second.insert(game.sourceId);
        } else {
            loose.emplace_back(game);
        }
    }
    std::ranges::stable_sort(launchers, {}, [](const auto& each) {
        return std::pair{std::ranges::find(launcherOrder, each.first.source) -
                             launcherOrder.begin(),
                         each.first.wine};
    });
    std::ranges::sort(consoles, {}, [](const auto& each) {
        return each.first.label;
    });
    std::vector<ShelfItem> shelf;
    for (auto& [launcher, titles] : launchers) {
        launcher.games = titles.size();
        shelf.emplace_back(std::move(launcher));
    }
    for (auto& [console, titles] : consoles) {
        console.games = titles.size();
        shelf.emplace_back(std::move(console));
    }
    std::ranges::move(loose, std::back_inserter(shelf));
    return shelf;
}

} // namespace

std::vector<ShelfItem> launcherShelf(const std::vector<Game>& games, const Launcher& launcher) {
    if (launcher.source == Source::Remote) {
        return hostShelf(games, launcher);
    }
    std::vector<ShelfItem> shelf;
    for (const Game& game : games) {
        if (holds(launcher, game)) {
            shelf.emplace_back(game);
        }
    }
    return shelf;
}

std::vector<ShelfItem> everyGameShelf(const std::vector<Game>& games) {
    std::vector<ShelfItem> shelf;
    for (const Title& title : gameTitles(games)) {
        shelf.emplace_back(entry(title, *title.copies.front()));
    }
    return shelf;
}

std::vector<ShelfItem> playerFolderShelf(const std::vector<Game>& games,
                                         const PlayerFolders& folders, std::string_view id) {
    std::vector<ShelfItem> shelf;
    const PlayerFolder* folder = folders.find(id);
    if (folder == nullptr) {
        return shelf;
    }
    const std::vector<Title> titles = gameTitles(games);
    const std::vector<Slotted> present = slotted(titles);
    for (const PlayerFolder* inside : folders.children(id)) {
        shelf.emplace_back(tileOf(*inside, folders, present));
    }
    for (const Slotted& each : present) {
        if (folders.holds(id, each.slot)) {
            shelf.emplace_back(entry(*each.title, *each.title->copies.front()));
        }
    }
    return shelf;
}

std::vector<ShelfItem> folderShelf(const std::vector<Game>& games, const PlayerFolders& folders,
                                   const Folder& folder) {
    struct Visitor {
        const std::vector<Game>& games;
        const PlayerFolders& folders;
        std::vector<ShelfItem> operator()(const Console& console) const {
            return consoleShelf(games, console);
        }
        std::vector<ShelfItem> operator()(const Launcher& launcher) const {
            return launcherShelf(games, launcher);
        }
        std::vector<ShelfItem> operator()(const FolderTile& tile) const {
            return playerFolderShelf(games, folders, tile.id);
        }
    };
    return std::visit(Visitor{games, folders}, folder);
}

std::vector<ShelfItem> flatShelf(const std::vector<Game>& games, const PlayerFolders& folders,
                                 std::vector<ShelfItem> shelf) {
    std::unordered_set<std::string> found;
    std::vector<ShelfItem> others;
    // `shelf` grows by what each folder on it holds; a folder never holds itself.
    for (std::size_t at = 0; at < shelf.size(); ++at) {
        if (const auto* game = std::get_if<Game>(&shelf[at])) {
            found.insert(game->id);
        } else if (const std::optional<Folder> folder = folderOf(shelf[at])) {
            std::ranges::move(folderShelf(games, folders, *folder), std::back_inserter(shelf));
        } else {
            others.push_back(std::move(shelf[at]));
        }
    }
    std::vector<ShelfItem> flat;
    for (const Title& title : gameTitles(games)) {
        const auto copy = std::ranges::find_if(title.copies, [&found](const Game* each) {
            return found.contains(each->id);
        });
        if (copy != title.copies.end()) {
            flat.emplace_back(entry(title, **copy));
        }
    }
    if (flat.empty()) {
        std::ranges::copy_if(games, std::back_inserter(flat), [&found](const Game& game) {
            return found.contains(game.id);
        });
    }
    std::ranges::move(others, std::back_inserter(flat));
    return flat;
}

FlatPages::FlatPages(std::vector<std::string> keys) : keys_{std::move(keys)} {
    std::ranges::sort(keys_);
    const auto repeated = std::ranges::unique(keys_);
    keys_.erase(repeated.begin(), repeated.end());
}

bool FlatPages::contains(std::string_view page) const {
    return std::ranges::binary_search(keys_, page);
}

void FlatPages::toggle(const std::string& page) {
    const auto at = std::ranges::lower_bound(keys_, page);
    if (at != keys_.end() && *at == page) {
        keys_.erase(at);
    } else {
        keys_.insert(at, page);
    }
}

std::string ShelfBrowser::page() const {
    return open_.empty() ? key(tab()) : key(open_.back().folder);
}

std::vector<ShelfItem> ShelfBrowser::shelf(const std::vector<Game>& games,
                                           const std::vector<SourceStatus>& sources,
                                           const std::vector<AddTile>& adds,
                                           const HomeChoices& home, const PlayerFolders& folders,
                                           const FlatPages& flat) {
    std::vector<ShelfItem> shelf = foldedShelf(games, sources, adds, home, folders);
    hasFolders_ = std::ranges::any_of(shelf, [](const ShelfItem& item) {
        return folderOf(item).has_value();
    });
    if (hasFolders_ && flat.contains(page())) {
        return flatShelf(games, folders, std::move(shelf));
    }
    return shelf;
}

std::vector<ShelfItem> ShelfBrowser::foldedShelf(const std::vector<Game>& games,
                                                 const std::vector<SourceStatus>& sources,
                                                 const std::vector<AddTile>& adds,
                                                 const HomeChoices& home,
                                                 const PlayerFolders& folders) {
    // A folder that stops being a tab while it shows leaves Library showing.
    if (sections_.setFolders(folders.tabs())) {
        open_.clear();
        returned_ = left_[key(tab())];
    }
    // A deleted folder closes, with the folders opened inside it.
    const auto gone = std::ranges::find_if(open_, [&folders](const Opened& opened) {
        const auto* tile = std::get_if<FolderTile>(&opened.folder);
        return tile != nullptr && folders.find(tile->id) == nullptr;
    });
    if (gone != open_.end()) {
        returned_ = backTo(static_cast<std::size_t>(gone - open_.begin()));
    }
    while (!open_.empty()) {
        Folder& folder = open_.back().folder;
        std::vector<ShelfItem> inside = folderShelf(games, folders, folder);
        if (auto* tile = std::get_if<FolderTile>(&folder)) {
            const std::vector<Title> titles = gameTitles(games);
            *tile = tileOf(*folders.find(tile->id), folders, slotted(titles));
            return inside;
        }
        if (!inside.empty()) {
            return inside;
        }
        returned_ = back();
    }
    switch (section()) {
    case Section::Home:
        return homeShelf(games, sources, adds, home, folders);
    case Section::Folder:
        return playerFolderShelf(games, folders, tab().folder);
    case Section::Library:
        break;
    }
    return libraryShelf(games, sources, adds, folders);
}

void ShelfBrowser::open(const Folder& folder, std::size_t from) {
    open_.push_back(Opened{.folder = folder, .from = from});
}

std::optional<std::size_t> ShelfBrowser::back() {
    if (open_.empty()) {
        return std::nullopt;
    }
    const std::size_t from = open_.back().from;
    open_.pop_back();
    return from;
}

std::optional<std::size_t> ShelfBrowser::top() {
    return backTo(0);
}

std::optional<std::size_t> ShelfBrowser::backTo(std::size_t depth) {
    if (depth >= open_.size()) {
        return std::nullopt;
    }
    const std::size_t from = open_[depth].from;
    open_.resize(depth);
    return from;
}

std::vector<Folder> ShelfBrowser::path() const {
    std::vector<Folder> out;
    out.reserve(open_.size());
    for (const Opened& opened : open_) {
        out.push_back(opened.folder);
    }
    return out;
}

void ShelfBrowser::leave(std::size_t focus) {
    left_[key(tab())] = open_.empty() ? focus : open_.front().from;
}

std::size_t ShelfBrowser::cycle(int delta) {
    open_.clear();
    return left_[key(sections_.cycle(delta))];
}

} // namespace opensu::library
