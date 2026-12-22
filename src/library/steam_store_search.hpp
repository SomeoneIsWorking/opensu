// steam_store_search — the apps Steam's store finds for a name. The store's search returns
// adult-only games whatever is asked of it, so where those are left out each app's content
// descriptors are read too.
#pragma once

#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "adult_games.hpp"
#include "game_identify.hpp"
#include "net/web_client.hpp"

namespace opensu::library::identify {

/// Where the store is asked, and whether adult-only games are among what it finds.
struct StorePlaces {
    /// `storesearch`'s store.
    std::string store;
    /// `GetItems` (`steam_items::itemsApi`).
    std::string items;
    AdultGames adult{AdultGames::Shown};
};

/// The apps Steam's store finds for `term`, best first. With adult games left out, a search whose
/// apps cannot be told apart fails.
[[nodiscard]] net::Result<std::vector<StoreApp>> searchStore(const std::stop_token& stop,
                                                             const net::WebClient& web,
                                                             std::string_view term,
                                                             const StorePlaces& places);

} // namespace opensu::library::identify
