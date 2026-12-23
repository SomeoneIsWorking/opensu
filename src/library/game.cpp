#include "game.hpp"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <memory>
#include <ranges>
#include <string>
#include <unordered_set>
#include <utility>

namespace opensu::library {
namespace {

using Clock = std::chrono::system_clock;

std::chrono::system_clock::time_point playedAt(const Game& game) {
    return game.lastPlayed.value_or(Clock::time_point{});
}

/// Drops repeated ids, keeping the first occurrence.
std::vector<Game> dedupe(std::vector<Game> games) {
    std::vector<Game> out;
    out.reserve(games.size());
    std::unordered_set<std::string> seen;
    seen.reserve(games.size());
    for (Game& game : games) {
        if (game.id.empty() || !seen.insert(game.id).second) {
            continue;
        }
        out.push_back(std::move(game));
    }
    return out;
}

/// A not installed Steam copy of each paired openSU's Steam game Steam here does not list,
/// so it can be installed here too.
void addSteamCopiesOfRemote(std::vector<Game>& games) {
    std::unordered_set<std::uint32_t> here;
    for (const Game& game : games) {
        if (game.source == Source::Steam) {
            if (const std::optional<std::uint32_t> app = steamAppOf(game)) {
                here.insert(*app);
            }
        }
    }
    std::vector<Game> added;
    for (const Game& game : games) {
        const std::optional<std::uint32_t> app =
            game.source == Source::Remote ? steamAppOf(game) : std::nullopt;
        if (!app || !here.insert(*app).second) {
            continue;
        }
        Game copy;
        copy.sourceId = std::to_string(*app);
        copy.id = "steam:" + copy.sourceId;
        copy.source = Source::Steam;
        copy.title = game.title;
        added.push_back(std::move(copy));
    }
    std::ranges::move(added, std::back_inserter(games));
}

} // namespace

const EmulatorOption* runningEmulator(const Game& game) noexcept {
    if (game.emulator.empty()) {
        return nullptr;
    }
    const auto runs = std::ranges::find(game.emulatorOptions, game.emulator, &EmulatorOption::name);
    return runs == game.emulatorOptions.end() ? nullptr : &*runs;
}

std::string_view label(Source source) {
    switch (source) {
    case Source::Steam:
        return "Steam";
    case Source::Epic:
        return "Epic";
    case Source::Gog:
        return "GOG";
    case Source::Rom:
        return "Emulator";
    case Source::Own:
        return "Your games";
    case Source::Remote:
        return "LAN";
    }
    return "Unknown";
}

std::optional<Source> sourceOfKey(std::string_view text) {
    for (const Source source :
         {Source::Steam, Source::Epic, Source::Gog, Source::Rom, Source::Own, Source::Remote}) {
        if (key(source) == text) {
            return source;
        }
    }
    return std::nullopt;
}

std::string key(Source source) {
    if (source == Source::Own) {
        return "own";
    }
    std::string out;
    for (const char c : label(source)) {
        out += static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    }
    return out;
}

void Catalog::add(std::unique_ptr<Provider> provider) {
    if (provider != nullptr) {
        providers_.push_back(std::move(provider));
    }
}

std::vector<std::unique_ptr<Provider>> Catalog::release() && {
    return std::move(providers_);
}

std::optional<SourceListing> readProvider(Provider& provider, const std::stop_token& stop) {
    SourceListing listing{.status = SourceStatus{.source = provider.source()}, .games = {}};
    try {
        listing.games = provider.list(stop);
        listing.status.friends = provider.hasFriends();
        if (std::optional<Notice> notice = provider.notice()) {
            listing.status.detail = std::move(notice->text);
            listing.status.signInAgain = notice->signInAgain;
        }
    } catch (const RequestStopped&) {
        return std::nullopt;
    } catch (const SourceAbsent& absent) {
        listing.status.availability = Availability::Absent;
        listing.status.detail = absent.what();
    } catch (const std::exception& error) {
        listing.status.availability = Availability::Attention;
        listing.status.detail = error.what();
    }
    return listing;
}

CatalogSnapshot assemble(const std::vector<Source>& sources,
                         const std::vector<SourceListing>& listings) {
    CatalogSnapshot snapshot;
    std::vector<Game> all;
    for (const Source source : sources) {
        const auto found = std::ranges::find(listings, source, [](const SourceListing& listing) {
            return listing.status.source;
        });
        if (found == listings.end()) {
            snapshot.sources.push_back(SourceStatus{
                .source = source, .availability = Availability::Loading, .detail = {}});
            continue;
        }
        snapshot.sources.push_back(found->status);
        all.insert(all.end(), found->games.begin(), found->games.end());
    }
    snapshot.games = dedupe(std::move(all));
    if (isReady(snapshot.sources, Source::Steam)) {
        addSteamCopiesOfRemote(snapshot.games);
    }
    order(snapshot.games);
    return snapshot;
}

void order(std::vector<Game>& games, bool installedFirst) {
    std::ranges::stable_sort(games, [installedFirst](const Game& a, const Game& b) {
        if (installedFirst && a.installed != b.installed) {
            return a.installed;
        }
        const Clock::time_point at = playedAt(a);
        const Clock::time_point bt = playedAt(b);
        if (at != bt) {
            return at > bt;
        }
        return a.title < b.title;
    });
}

bool isReady(const std::vector<SourceStatus>& sources, Source source) {
    return std::ranges::any_of(sources, [source](const SourceStatus& status) {
        return status.source == source && status.availability == Availability::Ready;
    });
}

bool isSteamAppId(std::string_view text) noexcept {
    return !text.empty() && std::ranges::all_of(text, [](unsigned char c) {
        return c >= '0' && c <= '9';
    });
}

std::optional<std::uint32_t> steamAppNumber(std::string_view text) noexcept {
    std::uint32_t app = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), app);
    return error == std::errc{} && end == text.data() + text.size() && app != 0 ? std::optional{app}
                                                                                : std::nullopt;
}

std::optional<std::uint32_t> steamAppOf(const Game& game) {
    constexpr std::string_view steamPrefix = "steam:";
    if (game.source == Source::Gog || game.source == Source::Epic || game.source == Source::Own) {
        return steamAppNumber(game.artworkKey);
    }
    const bool steam = game.source == Source::Steam ||
                       (game.source == Source::Remote && game.remote.source == key(Source::Steam));
    const std::string_view id = game.source == Source::Steam ? game.id : game.sourceId;
    if (!steam || !id.starts_with(steamPrefix)) {
        return std::nullopt;
    }
    return steamAppNumber(id.substr(steamPrefix.size()));
}

} // namespace opensu::library
