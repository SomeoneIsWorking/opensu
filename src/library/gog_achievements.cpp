#include "gog_achievements.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "clock/iso_time.hpp"
#include "game.hpp"
#include "gog_game_client.hpp"

namespace opensu::library::gog {
namespace {

using achievements::Achievement;
using nlohmann::json;

std::string textOf(const json& value, const char* key) {
    const auto found = value.find(key);
    return found != value.end() && found->is_string() ? found->get<std::string>() : std::string{};
}

} // namespace

std::vector<Achievement> readAchievements(std::string_view answer) {
    const json document = json::parse(answer, nullptr, false);
    const json::const_iterator items = document.find("items");
    if (!document.is_object() || items == document.end() || !items->is_array()) {
        throw std::runtime_error{"GOG's achievements answer has an unexpected shape"};
    }
    std::vector<Achievement> list;
    for (const json& item : *items) {
        if (!item.is_object()) {
            continue;
        }
        Achievement next{.id = textOf(item, "achievement_key"),
                         .title = textOf(item, "name"),
                         .text = textOf(item, "description"),
                         .secret = !item.value("visible", true),
                         .picture = textOf(item, "image_url_unlocked"),
                         .lockedPicture = textOf(item, "image_url_locked"),
                         .unlocked = {}};
        if (const std::string when = textOf(item, "date_unlocked"); !when.empty()) {
            next.unlocked = clock::parseIsoTime(when).value_or(0);
        }
        list.push_back(std::move(next));
    }
    return list;
}

std::vector<Achievement> askAchievements(const std::stop_token& stop, const net::WebClient& web,
                                         const Auth& auth, std::string_view id) {
    const std::optional<GameClient> client = askGameClient(stop, web, auth.endpoints(), id);
    if (!client) {
        return {};
    }
    const Token token = auth.gameToken(stop, *client);
    return readAchievements(bodyOf(web.get(stop,
                                           auth.endpoints().gameplay + "/clients/" + client->id +
                                               "/users/" + token.userId + "/achievements",
                                           {"Authorization: Bearer " + token.accessToken}),
                                   "achievements"));
}

} // namespace opensu::library::gog
