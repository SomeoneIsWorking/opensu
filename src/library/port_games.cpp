#include "port_games.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <functional>
#include <iterator>
#include <set>
#include <system_error>
#include <unordered_set>

#include <nlohmann/json.hpp>

#include "lucent/log.h"
#include "named_art.hpp"
#include "titles.hpp"

namespace opensu::library {
namespace {

using nlohmann::json;

/// A game the player added, here or on another openSU: no store or dump says which game it is.
bool added(const Game& game) {
    return game.source == Source::Own ||
           (game.source == Source::Remote && game.remote.source == key(Source::Own));
}

/// A game a port holds: what starts the port in it, its title and its box art.
struct HeldGame {
    /// As the port says it; empty for one of the shipped list.
    std::string slug;
    std::vector<std::string> args;
    std::string title;
    std::string boxArt;
};

/// The games of `X-OpenSU-Games`: `<slug>:<art>` for each, the art with its title (`namedArt`), `;`
/// between and after them. One not written so is left out, with a warning.
std::vector<HeldGame> declaredGames(const std::string& text) {
    std::vector<HeldGame> games;
    for (std::size_t start = 0; start < text.size();) {
        const std::size_t end = std::min(text.find(';', start), text.size());
        const std::string one = text.substr(start, end - start);
        start = end + 1;
        const std::size_t colon = one.find(':');
        const std::string boxArt = colon == std::string::npos ? "" : one.substr(colon + 1);
        std::string title = namedArtTitle(boxArt);
        if (colon == 0 || title.empty()) {
            lucent::warn("ports", "\"{}\" names no game a port holds", one);
            continue;
        }
        games.push_back({.slug = one.substr(0, colon),
                         .args = {"--title", one.substr(0, colon)},
                         .title = std::move(title),
                         .boxArt = boxArt});
    }
    return games;
}

/// What `text` says of the game `slug`: it is one thing for every game of the port, or
/// `<slug>:<thing>` for each that has one, `;` between them. Empty for nothing.
std::string_view saidOf(std::string_view text, std::string_view slug) {
    for (std::size_t start = 0; start < text.size();) {
        const std::size_t end = std::min(text.find(';', start), text.size());
        const std::string_view one = text.substr(start, end - start);
        start = end + 1;
        const std::size_t colon = one.find(':');
        if (colon == std::string_view::npos) {
            return one;
        }
        if (one.substr(0, colon) == slug) {
            return one.substr(colon + 1);
        }
    }
    return {};
}

/// The most players of the online game `X-OpenSU-Online` says for the game `slug`; 0 for none.
int onlinePlayersOf(std::string_view text, std::string_view slug) {
    const std::string_view number = saidOf(text, slug);
    if (number.empty()) {
        return 0;
    }
    int players = 0;
    const auto [read, failed] =
        std::from_chars(number.data(), number.data() + number.size(), players);
    if (failed != std::errc{} || read != number.data() + number.size() || players < 2) {
        lucent::warn("ports", "\"{}\" says no number of online players", number);
        return 0;
    }
    return players;
}

/// The words of `title` that tell games apart.
std::set<std::string> tellingWords(std::string_view title) {
    const std::string words = titleWords(title);
    std::set<std::string> out;
    for (std::size_t start = 0; start < words.size();) {
        const std::size_t end = std::min(words.find(' ', start), words.size());
        std::string word = words.substr(start, end - start);
        if (word != "the" && word != "of" && word != "and" && word != "a") {
            out.insert(std::move(word));
        }
        start = end + 1;
    }
    return out;
}

/// The library as ports look their games up in it: what no player added.
class Held {
  public:
    explicit Held(const std::vector<Game>& games) {
        for (const Game& game : games) {
            if (added(game)) {
                continue;
            }
            const std::string title = titleKey(sourceTitleOf(game));
            titles_.insert(title);
            if (game.source == Source::Rom && game.sourceId == "psx") {
                discs_.emplace(title, game.file);
            }
        }
    }

    /// The one of `spellings` the library has the game under; empty for none.
    [[nodiscard]] std::string title(const std::vector<std::string>& spellings) const {
        const auto found = std::ranges::find_if(spellings, [this](const std::string& spelt) {
            return titles_.contains(titleKey(spelt));
        });
        return found == spellings.end() ? std::string{} : *found;
    }
    /// The PlayStation disc of the game called `title`; empty for none.
    [[nodiscard]] std::filesystem::path disc(const std::string& title) const {
        const auto found = discs_.find(titleKey(title));
        return found == discs_.end() ? std::filesystem::path{} : found->second;
    }

  private:
    std::unordered_set<std::string> titles_;
    std::unordered_map<std::string, std::filesystem::path> discs_;
};

} // namespace

KnownPorts KnownPorts::shipped(const std::filesystem::path& assetsDir) {
    const std::filesystem::path file = assetsDir / "ports.json";
    KnownPorts known;
    std::ifstream in{file};
    try {
        const json document = json::parse(in);
        for (const json& names : document.at("spellings")) {
            known.spellings_.push_back(names.get<std::vector<std::string>>());
            for (const std::string& name : known.spellings_.back()) {
                known.spellingOf_.emplace(titleKey(name), known.spellings_.size() - 1);
            }
        }
        for (const json& entry : document.at("ports")) {
            const Port port{.name = entry.at("name").get<std::string>(),
                            .label = entry.value("label", entry.at("name").get<std::string>()),
                            .args = entry.value("args", std::vector<std::vector<std::string>>{}),
                            .games = entry.at("games").get<std::vector<std::string>>(),
                            .takesDisc = entry.value("takesDisc", false)};
            const std::size_t place = known.ports_.size();
            known.portOf_.emplace(titleKey(port.name), place);
            if (port.games.size() == 1) {
                for (const std::string& game : known.spellings(port.games.front())) {
                    known.portOf_.emplace(titleKey(game + port.name), place);
                    known.portOf_.emplace(titleKey(port.name + game), place);
                }
            }
            known.ports_.push_back(port);
        }
    } catch (const json::exception& error) {
        lucent::warn("ports", "{} cannot be read: {}", file.string(), error.what());
    }
    return known;
}

const KnownPorts::Port* KnownPorts::find(std::string_view title) const {
    const auto found = portOf_.find(titleKey(title));
    return found == portOf_.end() ? nullptr : &ports_[found->second];
}

std::vector<std::string> KnownPorts::spellings(const std::string& title) const {
    const auto found = spellingOf_.find(titleKey(title));
    return found == spellingOf_.end() ? std::vector{title} : spellings_[found->second];
}

void PortPicks::set(const std::string& id, std::string title) {
    titles_.insert_or_assign(id, std::move(title));
}

const std::string* PortPicks::of(const std::string& id) const {
    const auto found = titles_.find(id);
    return found == titles_.end() ? nullptr : &found->second;
}

std::vector<Game> splitPorts(std::vector<Game> games, const KnownPorts& known) {
    std::vector<Game> split;
    split.reserve(games.size());
    for (Game& game : games) {
        const KnownPorts::Port* port = known.find(game.title);
        std::vector<HeldGame> holds = declaredGames(game.declares.games);
        if (holds.empty() && port != nullptr && port->games.size() > 1) {
            for (std::size_t at = 0; at < port->games.size(); ++at) {
                holds.push_back(
                    {.slug = {},
                     .args = at < port->args.size() ? port->args[at] : std::vector<std::string>{},
                     .title = port->games[at],
                     .boxArt = {}});
            }
        }
        if (holds.empty()) {
            game.onlinePlayers = onlinePlayersOf(game.declares.online, {});
            game.modRules = saidOf(game.declares.mods, {});
            split.push_back(std::move(game));
            continue;
        }
        const std::string label = !game.declares.label.empty() ? game.declares.label
                                  : port != nullptr            ? port->label
                                                               : game.title;
        for (const HeldGame& one : holds) {
            Game held = game;
            const bool first = &one == &holds.front();
            if (!first) {
                held.id += "#" + titleKey(one.title);
                held.artworkKey.clear();
            }
            if (!first || !one.boxArt.empty()) {
                held.boxArt = one.boxArt;
                held.artwork.clear();
                held.artworkWide.clear();
                held.logo.clear();
                held.ownCover = false;
            }
            held.portOf = game.title;
            held.title = one.title;
            held.versionOf = one.title;
            held.portName = label;
            held.onlinePlayers = onlinePlayersOf(game.declares.online, one.slug);
            held.modRules = saidOf(game.declares.mods, one.slug);
            if (!held.launch.empty()) {
                held.launch.args.insert(held.launch.args.end(), one.args.begin(), one.args.end());
            }
            split.push_back(std::move(held));
        }
    }
    return split;
}

void applyPorts(std::vector<Game>& games, const KnownPorts& known, const PortPicks& picks) {
    const Held held{games};
    const auto spelt = [&held, &known](const std::string& title) {
        const std::string here = held.title(known.spellings(title));
        return here.empty() ? title : here;
    };
    for (Game& game : games) {
        const std::string& title = sourceTitleOf(game);
        if (!game.portOf.empty()) {
            game.versionOf = spelt(title);
            const KnownPorts::Port* port = known.find(game.portOf);
            if (port != nullptr && port->takesDisc && game.appImage &&
                game.declares.games.empty()) {
                game.portDisc = held.disc(game.versionOf);
            }
            continue;
        }
        const KnownPorts::Port* port = added(game) ? known.find(title) : nullptr;
        std::string label = !game.declares.label.empty() ? game.declares.label
                            : port != nullptr            ? port->label
                                                         : std::string{};
        bool ports = true;
        if (const std::string* picked = picks.of(game.id)) {
            game.versionOf = *picked;
        } else if (game.source == Source::Remote && !game.versionOf.empty()) {
            label = game.portName;
        } else if (added(game)) {
            // A game added under one of its other names is no port, but the same game.
            ports = !game.declares.game.empty() || port != nullptr;
            game.versionOf = !game.declares.game.empty() ? spelt(game.declares.game)
                             : port != nullptr           ? spelt(port->games.front())
                                                         : held.title(known.spellings(title));
        }
        const std::string own = titleKey(title);
        const std::string its = titleKey(game.versionOf);
        ports = ports && !its.empty();
        game.portTitled = ports && own != its;
        if (label.empty() && game.source != Source::Remote && own.find(its) == std::string::npos) {
            label = title;
        }
        game.portName = ports ? std::move(label) : std::string{};
    }
}

std::vector<std::string> portCandidates(const std::vector<Game>& games, const Game& port) {
    const std::set<std::string> wanted = tellingWords(port.title);
    struct Candidate {
        std::string title;
        std::string key;
        std::ptrdiff_t shared{0};
    };
    std::vector<Candidate> found;
    for (const Title& title : gameTitles(games)) {
        const auto game = std::ranges::find_if(title.copies, [&port](const Game* copy) {
            return copy->id != port.id && copy->portName.empty();
        });
        if (game == title.copies.end()) {
            continue;
        }
        const std::string& name = (*game)->title;
        std::string key = titleKey(name);
        if (key.empty()) {
            continue;
        }
        const std::ptrdiff_t shared =
            std::ranges::count_if(tellingWords(name), [&wanted](const std::string& word) {
                return wanted.contains(word);
            });
        found.push_back({.title = name, .key = std::move(key), .shared = shared});
    }
    std::ranges::sort(found, [](const Candidate& a, const Candidate& b) {
        return a.shared != b.shared ? a.shared > b.shared : a.key < b.key;
    });
    std::vector<std::string> titles;
    titles.reserve(found.size());
    for (Candidate& candidate : found) {
        titles.push_back(std::move(candidate.title));
    }
    return titles;
}

} // namespace opensu::library
