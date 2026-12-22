#include "wide_art.hpp"

#include <optional>
#include <stdexcept>
#include <utility>

#include "artwork_fetcher.hpp"
#include "gog_art.hpp"
#include "library/steam_items.hpp"
#include "lucent/log.h"

namespace opensu::artwork {
namespace {

net::Result<WideArtUrls> steamWideArt(const std::stop_token& stop, const net::WebClient& web,
                                      const RemoteSources& sources, std::uint32_t app,
                                      WideArt size) {
    const std::string plain = sources.steam + "/" + std::to_string(app) + "/";
    const bool large = size == WideArt::Large;
    WideArtUrls urls;
    const net::Result<std::string> answer =
        web.get(stop, library::steam_items::itemsUrl({app}, sources.steamItems));
    if (!answer) {
        return answer.as<WideArtUrls>("GetItems: ");
    }
    try {
        for (const library::steam_items::Item& item :
             library::steam_items::parseItems(*answer, sources.steamAssets)) {
            if (large && !item.largeHeroUrl.empty()) {
                urls.hero.push_back(item.largeHeroUrl);
            }
            if (!item.heroUrl.empty()) {
                urls.hero.push_back(item.heroUrl);
            }
        }
    } catch (const std::runtime_error& error) {
        lucent::warn("artwork", "Steam app {}: {}", app, error.what());
    }
    // An app Steam no longer sells has its art at the plain paths alone. GetItems names no logo.
    urls.hero.push_back(plain + "library_hero.jpg");
    if (large) {
        urls.logo.push_back(plain + "logo_2x.png");
    }
    urls.logo.push_back(plain + "logo.png");
    return urls;
}

net::Result<WideArtUrls> gogWideArt(const std::stop_token& stop, const net::WebClient& web,
                                    const RemoteSources& sources, const library::Game& game) {
    WideArtUrls urls;
    const net::Result<std::string> release = web.get(stop, sources.gogdb + "/" + game.sourceId);
    if (!release) {
        return net::isNotFound(release.error()) ? net::Result<WideArtUrls>{std::move(urls)}
                                                : release.as<WideArtUrls>("gamesdb: ");
    }
    if (std::string hero =
            gogImageUrl(*release, {.picture = "background", .formatter = {}, .extension = "jpg"});
        !hero.empty()) {
        urls.hero.push_back(std::move(hero));
    }
    if (std::string logo =
            gogImageUrl(*release, {.picture = "logo", .formatter = {}, .extension = "png"});
        !logo.empty()) {
        urls.logo.push_back(std::move(logo));
    }
    return urls;
}

} // namespace

std::optional<std::uint32_t> wideArtApp(const library::Game& game) {
    if (game.source != library::Source::Rom) {
        if (const std::optional<std::uint32_t> app = library::steamAppNumber(game.artworkKey)) {
            return app;
        }
    }
    return library::steamAppOf(game);
}

bool storeHasWideArt(const library::Game& game) {
    return wideArtApp(game).has_value() ||
           (game.source == library::Source::Gog && !game.sourceId.empty()) ||
           !game.heroUrl.empty() || !game.logoUrl.empty();
}

net::Result<WideArtUrls> storeWideArt(const std::stop_token& stop, const net::WebClient& web,
                                      const RemoteSources& sources, const library::Game& game,
                                      WideArt size) {
    if (const std::optional<std::uint32_t> app = wideArtApp(game)) {
        return steamWideArt(stop, web, sources, *app, size);
    }
    if (game.source == library::Source::Gog && !game.sourceId.empty()) {
        return gogWideArt(stop, web, sources, game);
    }
    WideArtUrls urls;
    if (!game.heroUrl.empty()) {
        urls.hero.push_back(game.heroUrl);
    }
    if (!game.logoUrl.empty()) {
        urls.logo.push_back(game.logoUrl);
    }
    return urls;
}

} // namespace opensu::artwork
