// steam_items — what Steam's public `IStoreBrowseService/GetItems` says of an app, keyless: its
// name, type, purchase option, store tags, maker, release and art; and the store tags' names, from
// the public `IStoreService/GetTagList`. An app's art lives under hashed paths this answer alone
// gives; the plain `steam/apps/<id>/` CDN paths 404 for apps that have them.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::library::steam_items {

inline constexpr std::string_view itemsApi =
    "https://api.steampowered.com/IStoreBrowseService/GetItems/v1/";
inline constexpr std::string_view assetHost =
    "https://shared.akamai.steamstatic.com/store_item_assets/";

inline constexpr std::string_view tagListApi =
    "https://api.steampowered.com/IStoreService/GetTagList/v1/";

/// How many of an app's tags `GetItems` is asked for: enough to reach a game's player-count tags
/// (Local Co-Op) under its genres.
inline constexpr int tagCount = 20;

/// The `GetItems` request for `apps`, of the API at `api`.
[[nodiscard]] std::string itemsUrl(const std::vector<std::uint32_t>& apps,
                                   std::string_view api = itemsApi);

/// One app as `GetItems` describes it.
struct Item {
    std::uint32_t app{0};
    std::string name;
    /// Steam's app type: 0 a game, 4 DLC.
    int type{-1};
    std::string storePath;
    std::string headerUrl;
    /// Its library portrait, the larger one when it has both; empty when it has none.
    std::string portraitUrl;
    /// Steam's content descriptors say adult-only, or frequent nudity or sexual content.
    bool adult{false};
    /// Its wide library art, and the same twice as large; empty when it has none.
    std::string heroUrl{};
    std::string largeHeroUrl{};
    /// Its wide store picture with its name on it, the larger one when it has both; empty for none.
    std::string capsuleUrl{};
    bool freeToKeep{false};
    /// Seconds since the epoch.
    std::int64_t freeToKeepEnds{0};
    /// Its store tags' ids, most voted first, at most `tagCount`.
    std::vector<std::uint32_t> tags{};
    /// The first developer it names; empty for none.
    std::string developer{};
    /// When the game first came out, or else when Steam released it, in seconds since the epoch;
    /// 0 for neither.
    std::int64_t released{0};
    /// It has a Steam Workshop.
    bool workshop{false};

    bool operator==(const Item&) const = default;
};

/// The items of a `GetItems` answer, their art under `host`. Throws `std::runtime_error` when it is
/// not its shape.
[[nodiscard]] std::vector<Item> parseItems(std::string_view body,
                                           std::string_view host = assetHost);

/// The `GetTagList` request, in English, of the API at `api`.
[[nodiscard]] std::string tagListUrl(std::string_view api = tagListApi);
/// Every store tag's name by its id. Throws `std::runtime_error` when it is not its shape.
[[nodiscard]] std::map<std::uint32_t, std::string> parseTagList(std::string_view body);

} // namespace opensu::library::steam_items
