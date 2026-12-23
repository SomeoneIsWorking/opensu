// GOG's and Epic's achievements against a local server standing in for both stores, with a stub
// legendary for the Epic session: the list, what is unlocked, and a store that cannot be asked.
#include "app/store_achievements.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "achievements/achievement_file.hpp"
#include "library/gog_achievements.hpp"
#include "library/gog_token.hpp"
#include "support/loopback_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using opensu::achievements::Achievement;
using opensu::app::StoreAchievements;
using opensu::library::Game;
using opensu::library::Source;
using opensu::test::reply;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

class FakeStores {
  public:
    FakeStores()
        : server_{[this](const lucent::http::Request& request) {
              return answer(request);
          }} {
    }

    [[nodiscard]] std::string base() const {
        return server_.base();
    }
    [[nodiscard]] int asked() const {
        const std::scoped_lock lock{mutex_};
        return asked_;
    }
    void refuse() {
        const std::scoped_lock lock{mutex_};
        refusing_ = true;
    }

  private:
    lucent::http::Response answer(const lucent::http::Request& request) {
        const std::scoped_lock lock{mutex_};
        const std::string target{request.target};
        const std::string signedInAs{request.header("Authorization").value_or("")};
        if (target == "/graphql") {
            ++asked_;
            const bool whole = request.body.find("\"sandbox\":\"SAND\"") != std::string::npos &&
                               request.body.find("\"account\":\"ME\"") != std::string::npos &&
                               signedInAs == "bearer EPIC";
            return refusing_ || !whole ? reply(500, "") : reply(200, R"({"data":{
                "Achievement":{"productAchievementsRecordBySandbox":{"achievements":[
                    {"achievement":{"name":"won","hidden":false,"unlockedDisplayName":"Winner",
                     "lockedDisplayName":"Win","unlockedDescription":"You won",
                     "lockedDescription":"Win once","unlockedIconLink":"http://p/won",
                     "lockedIconLink":"http://p/won-grey"}},
                    {"achievement":{"name":"egg","hidden":true,"unlockedDisplayName":"The egg",
                     "lockedDisplayName":"???","unlockedDescription":"Found it",
                     "lockedDescription":"???","unlockedIconLink":null,"lockedIconLink":null}}]}},
                "PlayerAchievement":{"playerAchievementGameRecordsBySandbox":{"records":[
                    {"playerAchievements":[{"playerAchievement":{"achievementName":"won",
                     "unlocked":true,"unlockDate":"2026-01-02T03:04:05.000Z"}}]}]}}}})");
        }
        if (target == "/products/7/os/windows/builds?generation=2") {
            return reply(200, R"({"items":[{"build_id":"1","branch":null,"link":")" + base() +
                                  R"(/manifest"}]})");
        }
        if (target == "/manifest") {
            return reply(200, R"({"clientId":"GAME","clientSecret":"KEY"})");
        }
        if (target.starts_with("/token?client_id=GAME&client_secret=KEY&")) {
            const bool kept = target.find("without_new_session=1") != std::string::npos &&
                              target.ends_with("refresh_token=REFRESH");
            return kept ? reply(200, R"({"access_token":"FOR-GAME","refresh_token":"OTHER",
                                         "expires_in":3600,"user_id":"42"})")
                        : reply(400, "");
        }
        if (target == "/clients/GAME/users/42/achievements" && signedInAs == "Bearer FOR-GAME") {
            return reply(200, R"({"total_count":2,"items":[
                {"achievement_id":"1","achievement_key":"FIRST","name":"First","description":"Go",
                 "image_url_unlocked":"http://p/1","image_url_locked":"http://p/1g","visible":true,
                 "date_unlocked":"2026-01-02T03:04:05+0000"},
                {"achievement_id":"2","achievement_key":"SECRET","name":"Hush","description":"Sh",
                 "image_url_unlocked":"http://p/2","image_url_locked":"http://p/2g",
                 "visible":false,"date_unlocked":null}]})");
        }
        return reply(404, "");
    }

    mutable std::mutex mutex_;
    int asked_{0};
    bool refusing_{false};
    opensu::test::LoopbackServer server_;
};

fs::path stubLegendary(const fs::path& dir) {
    fs::create_directories(dir / "legendary-config/metadata");
    std::ofstream{dir / "legendary-config/metadata/App.json"}
        << R"({"metadata":{"namespace":"SAND"}})";
    const fs::path stub = dir / "legendary";
    std::ofstream{stub} << "#!/bin/sh\n[ \"$1\" = get-token ] && "
                           "echo '{\"account_id\":\"ME\",\"access_token\":\"EPIC\"}'\n";
    fs::permissions(stub, fs::perms::owner_all);
    return stub;
}

bool until(const std::function<bool()>& holds) {
    for (int tries = 0; tries < 500; ++tries) {
        if (holds()) {
            return true;
        }
        std::this_thread::sleep_for(10ms);
    }
    return false;
}

Game gameOf(Source source, std::string id) {
    Game game;
    game.source = source;
    game.id = std::string{opensu::library::key(source)} + ":" + id;
    game.sourceId = std::move(id);
    game.title = game.id;
    game.installed = true;
    return game;
}

void testStores(const fs::path& dir) {
    constexpr std::int64_t when = 1767323045;
    FakeStores stores;
    opensu::library::gog::TokenStore::under(dir).save({"ACCESS", "REFRESH", "42", 4'000'000'000});
    StoreAchievements store{{.folder = dir / "achievements",
                             .dataDir = dir,
                             .epic = {.legendary = stubLegendary(dir).string(),
                                      .legendaryConfig = dir / "legendary-config",
                                      .store = stores.base() + "/graphql"},
                             .gog = {.auth = stores.base(),
                                     .embed = stores.base(),
                                     .content = stores.base(),
                                     .api = stores.base(),
                                     .gameplay = stores.base()}}};
    const Game epic = gameOf(Source::Epic, "App");
    const Game gog = gameOf(Source::Gog, "7");
    expect(StoreAchievements::serves(epic) && StoreAchievements::serves(gog) &&
               !StoreAchievements::serves(gameOf(Source::Rom, "x")),
           "an installed Epic or GOG game's achievements are its store's");

    const StoreAchievements::Clock::time_point start{};
    store.ask(epic, 10min, start);
    store.ask(gog, 10min, start);
    expect(until([&] {
               return fs::exists(store.fileOf(epic)) && fs::exists(store.fileOf(gog));
           }),
           "both stores' answers are kept");
    const std::vector<Achievement> ofEpic =
        opensu::achievements::readAchievements(store.fileOf(epic));
    expect(ofEpic.size() == 2 && ofEpic[0].title == "Winner" && ofEpic[0].unlocked == when &&
               ofEpic[0].lockedPicture == "http://p/won-grey",
           "Epic's unlocked one has its unlocked words and its time");
    expect(ofEpic[1].secret && ofEpic[1].title == "The egg" && !ofEpic[1].unlocked,
           "Epic's hidden one keeps its own words, marked secret");
    const std::vector<Achievement> ofGog =
        opensu::achievements::readAchievements(store.fileOf(gog));
    expect(ofGog.size() == 2 && ofGog[0].id == "FIRST" && ofGog[0].unlocked == when &&
               ofGog[1].secret && !ofGog[1].unlocked,
           "GOG's list has what is unlocked and what is secret");
    const auto saved = opensu::library::gog::TokenStore::under(dir).load();
    expect(saved && saved->refreshToken == "REFRESH", "the saved GOG sign-in stays as it was");

    store.ask(epic, 10min, start + 9min);
    store.ask(epic, 3min, start + 3min);
    expect(until([&] {
               return stores.asked() == 2;
           }),
           "a list is asked again only once it is old enough");
    stores.refuse();
    store.ask(epic, 0min, start + 20min);
    expect(until([&] {
               return stores.asked() == 3;
           }),
           "a store may refuse");
    expect(opensu::achievements::readAchievements(store.fileOf(epic)) == ofEpic,
           "a refusal leaves the list as it was");
}

void testManifest() {
    // zlib of {"clientId":"A","clientSecret":"B"}.
    constexpr unsigned char packed[] = {0x78, 0x9c, 0xab, 0x56, 0x4a, 0xce, 0xc9, 0x4c, 0xcd, 0x2b,
                                        0xf1, 0x4c, 0x51, 0xb2, 0x52, 0x72, 0x54, 0xd2, 0x81, 0x72,
                                        0x83, 0x53, 0x93, 0x8b, 0x52, 0x4b, 0x94, 0xac, 0x94, 0x9c,
                                        0x94, 0x6a, 0x01, 0xce, 0x60, 0x0b, 0x3d};
    const auto client = opensu::library::gog::clientIn(
        std::string_view{reinterpret_cast<const char*>(packed), sizeof packed});
    expect(client && client->id == "A" && client->secret == "B",
           "a compressed manifest names the game's client");
    expect(!opensu::library::gog::clientIn("x\x9c broken"), "a broken manifest names none");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "store-achievements"};
    testStores(scratch.path());
    testManifest();
    std::printf("store_achievements: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
