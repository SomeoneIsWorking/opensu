// Steam tags: which games are Steam apps, their tags asked of a stand-in GetItems in the
// background and kept in a file, and the genre layout Auto takes from them.
#include "library/steam_tags.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include <unistd.h>

#include "settings/video_settings.hpp"
#include "support/loopback_server.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using paintedwall::library::Game;
using paintedwall::library::Source;
using paintedwall::library::SteamTags;
using paintedwall::settings::TouchLayout;
using paintedwall::test::LoopbackServer;
using paintedwall::test::reply;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

Game steamGame(const std::string& app) {
    Game game;
    game.source = Source::Steam;
    game.id = "steam:" + app;
    return game;
}

void testAppOf() {
    using paintedwall::library::steamAppOf;
    expect(steamAppOf(steamGame("730")) == 730U, "a Steam game is its app");
    Game remote;
    remote.source = Source::Remote;
    remote.remote.source = "steam";
    remote.sourceId = "steam:1145360";
    expect(steamAppOf(remote) == 1145360U, "a Steam game on another Painted Wall is its app there");
    remote.remote.source = "rom";
    remote.sourceId = "rom:gba:x";
    expect(!steamAppOf(remote), "a ROM over there is none");
    expect(!steamAppOf(steamGame("x7")), "an id that is no number is none");
}

void testFetchAndKeep(const fs::path& dir) {
    std::atomic<int> asked{0};
    std::atomic<int> namesAsked{0};
    LoopbackServer steam{[&asked, &namesAsked](const lucent::http::Request& request) {
        if (request.target.starts_with("/taglist")) {
            ++namesAsked;
            return reply(200, R"({"response":{"version_hash":"1","tags":[
                {"tagid":3859,"name":"Multiplayer"},{"tagid":42804,"name":"Action Roguelike"}]}})");
        }
        ++asked;
        const bool both = request.target.find("730") != std::string::npos &&
                          request.target.find("1145360") != std::string::npos &&
                          request.target.find("include_tag_count") != std::string::npos;
        return both ? reply(200, R"({"response":{"store_items":[
            {"appid":730,"success":1,"name":"Counter-Strike 2","tagids":[1663,1774,3859]},
            {"appid":1145360,"success":1,"name":"Hades","tagids":[42804,3959]}]}})")
                    : reply(404, "{}");
    }};
    const fs::path file = dir / "steam-tags.json";
    {
        SteamTags tags{file, steam.base() + "/items", steam.base() + "/taglist"};
        tags.want({steamGame("730"), steamGame("1145360"), Game{}});
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{20};
        while (!tags.of(1145360) && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds{5});
        }
        expect(tags.of(730) == std::vector<std::uint32_t>{1663, 1774, 3859},
               "an app's tags arrive in their order");
        expect(tags.of(1145360) == std::vector<std::uint32_t>{42804, 3959},
               "both apps in one request");
        while (tags.names().empty() && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds{5});
        }
        expect(tags.names().at(42804) == "Action Roguelike", "the tags' names arrive");
        expect(tags.arrivals() >= 2, "each arrival is counted");
        std::vector<Game> games{steamGame("730"), steamGame("1"), Game{}};
        tags.apply(games);
        expect(games[0].tags == std::vector<std::uint32_t>{1663, 1774, 3859} &&
                   games[1].tags.empty() && games[2].tags.empty(),
               "a Steam game takes its known tags; one not known and a game of no app none");
        tags.want({steamGame("730")});
    }
    expect(asked == 1, "an app known is not asked again");
    expect(namesAsked == 1, "the names are asked once a run");
    SteamTags again{file, steam.base() + "/items", steam.base() + "/taglist"};
    expect(again.of(730) == std::vector<std::uint32_t>{1663, 1774, 3859},
           "the tags are kept for the next run");
    expect(again.names().at(3859) == "Multiplayer", "and their names");
    again.want({steamGame("730")});
    std::this_thread::sleep_for(std::chrono::milliseconds{50});
    expect(namesAsked == 1, "names kept are not asked again");
    std::filesystem::path older = dir / "older.json";
    {
        std::FILE* out = std::fopen(older.c_str(), "w");
        std::fputs(R"({"730":[1663]})", out);
        std::fclose(out);
    }
    SteamTags oldKind{older, steam.base() + "/items", steam.base() + "/taglist"};
    expect(!oldKind.of(730), "a file of the older kind is asked again");
}

void testGenres() {
    using paintedwall::settings::touchLayoutOfTags;
    const std::vector<std::uint32_t> counterStrike{1663, 1774, 3859};
    const std::vector<std::uint32_t> raceThenShoot{699, 1663};
    const std::vector<std::uint32_t> celeste{3877, 5379};
    const std::vector<std::uint32_t> topDown{4637, 1774};
    expect(touchLayoutOfTags(counterStrike) == TouchLayout::Shooter, "an FPS takes the Shooter");
    expect(touchLayoutOfTags(raceThenShoot) == TouchLayout::Racing, "the most voted genre wins");
    expect(touchLayoutOfTags(celeste) == TouchLayout::Platformer, "a precision platformer");
    expect(!touchLayoutOfTags(topDown), "a top-down shooter aims with no mouse, so none");
}

} // namespace

int main() try {
    const fs::path dir =
        fs::path{PAINTEDWALL_TEST_SCRATCH} / ("steam-tags-" + std::to_string(getpid()));
    fs::remove_all(dir);
    testAppOf();
    testFetchAndKeep(dir);
    testGenres();
    fs::remove_all(dir);
    std::printf("steam_tags: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
