#include "match_pick.hpp"

#include "named_art.hpp"
#include "rom_systems.hpp"

namespace opensu::library {

namespace {

constexpr std::string_view romTarget = "rom:";
constexpr std::string_view addedTarget = "added";
constexpr std::string_view steamTarget = "steam";

} // namespace

MatchKind matchKindOf(const Game& game) {
    if (game.source == Source::Remote) {
        if (game.matchAs.empty()) {
            return MatchKind::None;
        }
        return game.matchAs.starts_with(romTarget) ? MatchKind::LibretroTitle : MatchKind::SteamApp;
    }
    if (game.source == Source::Rom) {
        const roms::RomSystem* system = roms::systemByKey(game.sourceId);
        return system != nullptr && !system->libretroName.empty() ? MatchKind::LibretroTitle
                                                                  : MatchKind::None;
    }
    return MatchKind::SteamApp;
}

std::string matchTargetOf(const Game& game) {
    switch (matchKindOf(game)) {
    case MatchKind::None:
        return {};
    case MatchKind::LibretroTitle:
        return std::string{romTarget} + game.sourceId;
    case MatchKind::SteamApp:
        break;
    }
    return std::string{game.source == Source::Own ? addedTarget : steamTarget};
}

bool matchedAsAdded(const Game& game) {
    return game.source == Source::Own || game.matchAs == addedTarget;
}

std::string matchSystemOf(const Game& game) {
    return game.source == Source::Remote ? game.matchAs.substr(romTarget.size()) : game.sourceId;
}

std::string matchedText(const Game& game) {
    if (!game.boxArt.empty()) {
        const std::optional<NamedArt> art = namedArt(game.boxArt);
        if (!art) {
            return game.boxArt + " box art";
        }
        const std::string title = art->title.empty() ? std::string{} : art->title + " · ";
        switch (art->kind) {
        case NamedArt::Kind::BoxArt:
            return title + roms::systemLabel(art->of) + " box art";
        case NamedArt::Kind::Steam:
            return title + "Steam app " + art->of;
        case NamedArt::Kind::SteamGridDb:
            return title + "SteamGridDB game " + art->of;
        }
    }
    switch (matchKindOf(game)) {
    case MatchKind::None:
        return "None";
    case MatchKind::LibretroTitle:
        return game.matchTitle.empty() ? std::string{"Box art found by its file's name"}
                                       : game.matchTitle + " · box art";
    case MatchKind::SteamApp:
        break;
    }
    if (game.artworkKey.empty()) {
        // A Steam game with no pick is its own app.
        if (game.source != Source::Steam || game.sourceId.empty()) {
            return "None";
        }
        return game.title + " · Steam app " + game.sourceId;
    }
    std::string title = game.matchTitle;
    if (title.empty() && game.source == Source::Steam && game.artworkKey == game.sourceId) {
        title = game.title;
    }
    const std::string app = "Steam app " + game.artworkKey;
    return title.empty() ? app : title + " · " + app;
}

void applyMatchPicks(const settings::SettingLayers& layers, std::vector<Game>& games) {
    for (Game& game : games) {
        const std::string* pick =
            layers.at(settings::Layer{settings::Layer::Kind::Game, dataId(game)}, matchKey);
        if (pick == nullptr || pick->empty()) {
            continue;
        }
        const MatchKind kind = matchKindOf(game);
        const bool boxArt = game.source == Source::Own && pick->starts_with(boxArtPick);
        if (kind == MatchKind::None ||
            (kind == MatchKind::SteamApp && !boxArt && !isSteamAppId(*pick))) {
            continue;
        }
        game.boxArt = boxArt ? pick->substr(boxArtPick.size()) : std::string{};
        game.artworkKey = boxArt ? std::string{} : *pick;
        const std::string* title =
            layers.at(settings::Layer{settings::Layer::Kind::Game, dataId(game)}, matchTitleKey);
        game.matchTitle = title != nullptr ? *title : std::string{};
        if (kind == MatchKind::LibretroTitle && game.matchTitle.empty()) {
            game.matchTitle = *pick;
        }
        game.artwork.clear();
        game.ownCover = false;
        game.artworkWide.clear();
        game.logo.clear();
    }
}

} // namespace opensu::library
