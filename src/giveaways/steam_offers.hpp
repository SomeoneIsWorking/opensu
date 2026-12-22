// steam_offers — Steam's limited-time free-to-keep games from its public store (no sign-in, no
// key): the store search for specials whose price is now nothing gives the app ids (a row with
// `data-discount="100"`), and `library::steam_items` says of each whether its best
// purchase option is free to keep (`is_free_to_keep`, a free-to-play game is not) and until when
// (`free_to_keep_ends`), and its art.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "library/adult_games.hpp"
#include "library/steam_items.hpp"
#include "offer.hpp"

namespace opensu::giveaways::steam {

/// A GET and the headers it is sent with.
struct Request {
    std::string url;
    std::vector<std::string> headers;
};

/// The search for specials free now, at US prices. Steam leaves adult-only apps out of an anonymous
/// one that states no preference for them.
[[nodiscard]] Request searchRequest(library::AdultGames adult);
/// What Steam says of `apps`.
[[nodiscard]] Request itemsRequest(const std::vector<std::uint32_t>& apps,
                                   library::AdultGames adult);

/// The app ids of a search answer whose rows are discounted 100%. Throws `std::runtime_error`
/// when the answer is not the search's shape.
[[nodiscard]] std::vector<std::uint32_t> parseSearch(std::string_view body);

using library::steam_items::Item;
using library::steam_items::itemsUrl;
using library::steam_items::parseItems;

/// The item as an offer when it is a game or DLC free to keep that `adult` allows.
[[nodiscard]] std::optional<Offer> freeToKeep(const Item& item, library::AdultGames adult);

} // namespace opensu::giveaways::steam
