#include "offer_feed.hpp"

#include <algorithm>
#include <array>
#include <exception>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string_view>
#include <utility>

#include "epic_offers.hpp"
#include "gog_offers.hpp"
#include "lucent/log.h"
#include "steam_offers.hpp"

namespace opensu::giveaways {
namespace {

using library::AdultGames;

/// The body of `url`, ended by `stop`; throws with why when there is none.
std::string fetch(const net::WebClient& web, const std::stop_token& stop, const std::string& url,
                  const std::vector<std::string>& headers = {}) {
    net::Result<std::string> body = web.get(stop, url, headers);
    if (!body) {
        throw std::runtime_error{body.stopped() ? "stopped" : body.error()};
    }
    return *std::move(body);
}

// Epic sells no adult-only games.
std::vector<Offer> readEpic(const net::WebClient& web, const std::stop_token& stop,
                            AdultGames /*adult*/) {
    return epic::parsePromotions(fetch(web, stop, std::string{epic::promotionsUrl}));
}

std::vector<Offer> readGog(const net::WebClient& web, const std::stop_token& stop,
                           AdultGames adult) {
    std::vector<Offer> offers;
    if (const std::optional<std::string> section =
            gog::giveawaySection(fetch(web, stop, std::string{gog::homePageUrl}))) {
        const gog::Giveaway giveaway =
            gog::parseGiveaway(fetch(web, stop, gog::sectionUrl(*section)));
        const std::vector<gog::Product> found =
            gog::parseCatalog(fetch(web, stop, gog::searchUrl(giveaway.title)));
        if (gog::allowed(giveaway, found, adult)) {
            offers.push_back(gog::giveawayOffer(giveaway, found));
        }
    }
    for (const gog::Product& product :
         gog::parseCatalog(fetch(web, stop, std::string{gog::discountedFreeUrl}))) {
        if (std::optional<Offer> offer = gog::discountedToFree(product, adult);
            offer && std::ranges::find(offers, offer->id, &Offer::id) == offers.end()) {
            offers.push_back(std::move(*offer));
        }
    }
    return offers;
}

std::vector<Offer> readSteam(const net::WebClient& web, const std::stop_token& stop,
                             AdultGames adult) {
    const steam::Request search = steam::searchRequest(adult);
    const std::vector<std::uint32_t> apps =
        steam::parseSearch(fetch(web, stop, search.url, search.headers));
    std::vector<Offer> offers;
    if (apps.empty()) {
        return offers;
    }
    const steam::Request items = steam::itemsRequest(apps, adult);
    for (const steam::Item& item : steam::parseItems(fetch(web, stop, items.url, items.headers))) {
        if (std::optional<Offer> offer = steam::freeToKeep(item, adult)) {
            offers.push_back(std::move(*offer));
        }
    }
    return offers;
}

} // namespace

std::vector<StoreRead> readStores(const net::WebClient& web, const std::stop_token& stop,
                                  AdultGames adult) {
    using Reader =
        std::vector<Offer> (*)(const net::WebClient&, const std::stop_token&, AdultGames);
    const std::array<std::pair<library::Source, Reader>, 3> readers{
        std::pair{library::Source::Epic, &readEpic},
        std::pair{library::Source::Gog, &readGog},
        std::pair{library::Source::Steam, &readSteam},
    };
    std::vector<StoreRead> reads;
    for (const auto& [store, reader] : readers) {
        if (stop.stop_requested()) {
            break;
        }
        StoreRead read{store, {}, {}};
        try {
            read.offers = reader(web, stop, adult);
            lucent::info("giveaways", "{}: {} free to keep", library::label(store),
                         read.offers.size());
        } catch (const std::exception& error) {
            if (stop.stop_requested()) {
                break;
            }
            read.error = error.what();
            lucent::warn("giveaways", "{}: {}", library::label(store), read.error);
        }
        reads.push_back(std::move(read));
    }
    return reads;
}

} // namespace opensu::giveaways
