#include "offer_list.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <set>
#include <string>
#include <tuple>
#include <utility>

#include "library/titles.hpp"
#include "lucent/text.h"

namespace opensu::giveaways {
namespace {

constexpr std::array storeOrder{library::Source::Steam, library::Source::Gog,
                                library::Source::Epic};
constexpr Seconds minute = 60;
constexpr Seconds hour = 60 * minute;
constexpr Seconds day = 24 * hour;

std::string count(Seconds amount, const char* unit) {
    return lucent::text::counted(static_cast<std::size_t>(amount), unit);
}

} // namespace

std::string spanText(Seconds seconds) {
    if (seconds >= 2 * day) {
        return count(seconds / day, "day");
    }
    if (seconds >= hour) {
        return count(seconds / hour, "hour");
    }
    return count(std::max<Seconds>(seconds / minute, 1), "minute");
}

namespace {

/// Where `store` stands: turned-on stores first, each group in the store order.
std::size_t rank(library::Source store, const std::vector<library::Source>& turnedOn) {
    const auto at =
        static_cast<std::size_t>(std::ranges::find(storeOrder, store) - storeOrder.begin());
    const bool on = std::ranges::find(turnedOn, store) != turnedOn.end();
    return (on ? 0 : storeOrder.size()) + at;
}

} // namespace

namespace {

/// The store `source`'s games are from: itself, or the one a plugin has the games of.
std::string_view storeKey(library::Source source) {
    const library::SourceInfo& info = source.info();
    return info.gamesOf.empty() ? info.key : info.gamesOf;
}

/// The library's games in the stores that give offers, by the store's id and by title, each title
/// keyed once however many offers are asked about.
class OwnedGames {
  public:
    explicit OwnedGames(const std::vector<library::Game>& games) {
        for (const library::Game& game : games) {
            const auto store = std::ranges::find(storeOrder, storeKey(game.source), storeKey);
            if (store == storeOrder.end()) {
                continue;
            }
            ids_.emplace(*store, game.sourceId);
            titles_.emplace(*store, library::titleKey(game.title));
        }
    }

    /// Whether the offer's game is here in the offer's store: by the store's id, else by title.
    [[nodiscard]] bool contains(const Offer& offer) const {
        const std::string title = library::titleKey(offer.title);
        return ids_.contains({offer.store, offer.id}) ||
               (!title.empty() && titles_.contains({offer.store, title}));
    }

  private:
    std::set<std::pair<library::Source, std::string>> ids_;
    std::set<std::pair<library::Source, std::string>> titles_;
};

} // namespace

std::vector<ShownOffer> shownOffers(const Board& board, const std::vector<library::Game>& games,
                                    const ListRules& rules) {
    const OwnedGames owned{games};
    std::vector<ShownOffer> shown;
    for (const Offer& offer : board.offers) {
        if (ended(offer, rules.now)) {
            continue;
        }
        const auto art = board.art.find(key(offer));
        shown.push_back(ShownOffer{offer, owned.contains(offer),
                                   art == board.art.end() ? std::filesystem::path{} : art->second});
    }
    std::ranges::stable_sort(shown, [&rules](const ShownOffer& a, const ShownOffer& b) {
        const auto order = [&rules](const Offer& offer) {
            // An offer with no end date sorts after the ones that end.
            return std::tuple{rank(offer.store, rules.turnedOn), upcoming(offer, rules.now),
                              offer.ends == 0 ? std::numeric_limits<Seconds>::max() : offer.ends};
        };
        return order(a.offer) < order(b.offer);
    });
    return shown;
}

Seconds nextChange(const Board& board, Seconds now) {
    Seconds next = std::numeric_limits<Seconds>::max();
    for (const Offer& offer : board.offers) {
        for (const Seconds at : {offer.starts, offer.ends}) {
            if (at > now) {
                next = std::min(next, at);
            }
        }
    }
    return next;
}

std::string whenText(const Offer& offer, Seconds now) {
    if (upcoming(offer, now)) {
        return "Free in " + spanText(offer.starts - now);
    }
    if (offer.ends == 0) {
        return "No end date";
    }
    return "Ends in " + spanText(offer.ends - now);
}

} // namespace opensu::giveaways
