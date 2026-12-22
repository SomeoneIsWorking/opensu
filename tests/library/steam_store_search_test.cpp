// A name searched in Steam's store, with adult-only games and without them.
#include "library/steam_store_search.hpp"

#include <cstdio>
#include <stop_token>
#include <string>
#include <vector>

#include "support/loopback_server.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::library::AdultGames;
using opensu::test::expect;
using opensu::test::reply;
namespace identify = opensu::library::identify;
namespace http = lucent::http;

/// Steam's store with two apps for every name, the first adult-only.
struct Steam {
    bool describes{true};
    std::vector<std::string> asked;
    opensu::test::LoopbackServer server{[this](const http::Request& request) {
        const bool search = request.path() == "/api/storesearch/";
        asked.push_back(search ? "search" : "items");
        if (search) {
            return reply(200, R"({"total":2,"items":[
                {"type":"app","name":"Adult","id":10},{"type":"app","name":"Plain","id":20}]})");
        }
        if (!describes) {
            return reply(500, "{}");
        }
        return reply(200, R"({"response":{"store_items":[
            {"appid":10,"success":1,"name":"Adult","content_descriptorids":[3]},
            {"appid":20,"success":1,"name":"Plain","content_descriptorids":[2,5]}]}})");
    }};

    [[nodiscard]] opensu::net::Result<std::vector<identify::StoreApp>> search(AdultGames adult) {
        return identify::searchStore(
            std::stop_token{}, opensu::net::WebClient{}, "Plain",
            {.store = server.base(), .items = server.base() + "/items", .adult = adult});
    }
};

void shownAsksOnce() {
    Steam steam;
    const auto found = steam.search(AdultGames::Shown);
    expect(found && found->size() == 2, "every app the store finds");
    expect(steam.asked == std::vector<std::string>{"search"}, "in one request");
}

void leftOutTellsThemApart() {
    Steam steam;
    const auto found = steam.search(AdultGames::LeftOut);
    expect(found && found->size() == 1 && found->front().appId == "20",
           "the adult-only app is left out");
    steam.describes = false;
    expect(!steam.search(AdultGames::LeftOut),
           "and nothing is found when they cannot be told apart");
}

} // namespace

int main() try {
    shownAsksOnce();
    leftOutTellsThemApart();
    std::printf("steam_store_search: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
