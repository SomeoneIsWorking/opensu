#include "steam_store_search.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <exception>
#include <iterator>
#include <set>

#include "steam_items.hpp"

namespace opensu::library::identify {
namespace {

std::uint32_t numberOf(const StoreApp& app) {
    std::uint32_t number = 0;
    static_cast<void>(
        std::from_chars(app.appId.data(), app.appId.data() + app.appId.size(), number));
    return number;
}

} // namespace

net::Result<std::vector<StoreApp>> searchStore(const std::stop_token& stop,
                                               const net::WebClient& web, std::string_view term,
                                               const StorePlaces& places) {
    const net::Result<std::string> answer = web.get(stop, storeSearchUrl(term, places.store));
    if (!answer) {
        return answer.as<std::vector<StoreApp>>();
    }
    std::vector<StoreApp> apps = parseStoreSearch(*answer);
    if (places.adult == AdultGames::Shown || apps.empty()) {
        return apps;
    }
    std::vector<std::uint32_t> numbers;
    std::ranges::transform(apps, std::back_inserter(numbers), numberOf);
    const net::Result<std::string> described =
        web.get(stop, steam_items::itemsUrl(numbers, places.items));
    if (!described) {
        return described.as<std::vector<StoreApp>>();
    }
    std::set<std::uint32_t> allowed;
    try {
        for (const steam_items::Item& item : steam_items::parseItems(*described)) {
            if (!item.adult) {
                allowed.insert(item.app);
            }
        }
    } catch (const std::exception& error) {
        return net::Failure{error.what()};
    }
    std::erase_if(apps, [&allowed](const StoreApp& app) {
        return !allowed.contains(numberOf(app));
    });
    return apps;
}

} // namespace opensu::library::identify
