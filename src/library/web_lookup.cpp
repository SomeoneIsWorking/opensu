#include "web_lookup.hpp"

#include <algorithm>

#include "library/game_identify.hpp"
#include "lucent/text.h"
#include "net/web_client.hpp"

namespace opensu::library {
namespace {

constexpr std::string_view gamePlace = "{game}";
constexpr std::string_view storePlace = "{store}";

std::string steamPage(std::string_view appId) {
    const bool isId = !appId.empty() && std::ranges::all_of(appId, [](char c) {
        return c >= '0' && c <= '9';
    });
    return isId ? std::string{identify::steamStore} + "/app/" + std::string{appId} : std::string{};
}

/// Puts `value` in every `place` of `address`; false when there is one and `value` is empty.
bool fill(std::string& address, std::string_view place, const std::string& value) {
    for (std::size_t at = address.find(place); at != std::string::npos;
         at = address.find(place, at + value.size())) {
        if (value.empty()) {
            return false;
        }
        address.replace(at, place.size(), value);
    }
    return true;
}

} // namespace

std::string storePageOf(const Game& game) {
    switch (game.source) {
    case Source::Steam:
        return steamPage(game.sourceId);
    case Source::Epic:
        return "https://store.epicgames.com/en-US/browse?q=" +
               net::percentEncode(sourceTitleOf(game));
    case Source::Gog:
        return "https://www.gog.com/en/games?query=" + net::percentEncode(sourceTitleOf(game));
    case Source::Own:
        return steamPage(game.artworkKey);
    case Source::Rom:
    case Source::Remote:
        break;
    }
    return {};
}

std::optional<std::string> filledAddress(std::string_view address, const Game* game) {
    std::string filled{address};
    if (!fill(filled, storePlace, game == nullptr ? std::string{} : storePageOf(*game)) ||
        !fill(filled, gamePlace,
              game == nullptr ? std::string{} : net::percentEncode(game->title))) {
        return std::nullopt;
    }
    return filled;
}

std::optional<std::string> webAddressOf(std::string_view typed) {
    const std::string_view text = lucent::text::trim(typed);
    if (text.empty() || text.find_first_of(" \t\r\n") != std::string_view::npos) {
        return std::nullopt;
    }
    if (text.starts_with("https://") || text.starts_with("http://") || text == storePlace) {
        return std::string{text};
    }
    if (text.find("://") != std::string_view::npos ||
        text.substr(0, text.find('/')).find('.') == std::string_view::npos) {
        return std::nullopt;
    }
    return "https://" + std::string{text};
}

} // namespace opensu::library
