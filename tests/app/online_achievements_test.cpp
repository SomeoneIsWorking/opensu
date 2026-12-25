// GOG's, Epic's and RetroAchievements' lists against a local server standing in for all three, with
// a stub legendary for the Epic session: the list, what is unlocked, and one that cannot be asked.
#include "app/online_achievements.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "achievements/achievement_file.hpp"
#include "library/gog_achievements.hpp"
#include "library/gog_game_client.hpp"
#include "library/gog_token.hpp"
#include "support/loopback_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using opensu::achievements::Achievement;
using opensu::app::OnlineAchievements;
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
        return retro(request);
    }

    /// RetroAchievements: game 5 for the ROM's hash, read with the token TOKEN or the key KEY.
    static lucent::http::Response retro(const lucent::http::Request& request) {
        const std::string target{request.target};
        const std::string body{request.body};
        const bool signedIn = body.find("u=Player&t=TOKEN") != std::string::npos;
        if (target == "/dorequest.php" && body.starts_with("r=gameid&m=")) {
            // The MD5 of "game".
            return reply(200, body == "r=gameid&m=c8d46d341bea4fd5bff866a65ff8aea9"
                                  ? R"({"Success":true,"GameID":5})"
                                  : R"({"Success":true,"GameID":0})");
        }
        if (target == "/dorequest.php" && body.starts_with("r=achievementsets&") && signedIn) {
            return reply(200, R"({"Success":true,"GameId":5,"Title":"G","ConsoleId":6,
                "ImageIconUrl":"http://p/g.png","Sets":[{"AchievementSetId":1,"GameId":5,
                "Title":"","Type":"core","ImageIconUrl":"http://p/g.png","Leaderboards":[],
                "Achievements":[
                {"ID":10,"Title":"Ten","Description":"Do ten","Flags":3,"Points":5,
                 "MemAddr":"0xh0=1","Author":"a","BadgeName":"b10","Created":1,"Modified":1,
                 "BadgeURL":"http://p/b10","BadgeLockedURL":"http://p/b10-lock"},
                {"ID":9,"Title":"Nine","Description":"Do nine","Flags":3,"Points":5,
                 "MemAddr":"0xh0=1","Author":"a","BadgeName":"b9","Created":1,"Modified":1,
                 "BadgeURL":"http://p/b9","BadgeLockedURL":"http://p/b9-lock"},
                {"ID":8,"Title":"Draft","Description":"","Flags":5,"Points":5,
                 "MemAddr":"0xh0=1","Author":"a","BadgeName":"b8","Created":1,"Modified":1,
                 "BadgeURL":"http://p/b8","BadgeLockedURL":"http://p/b8-lock"}]}]})");
        }
        if (target == "/dorequest.php" && body.starts_with("r=unlocks&") && signedIn) {
            return reply(200, R"({"Success":true,"UserUnlocks":[9,10,101000001]})");
        }
        if (target == "/API/API_GetGameInfoAndUserProgress.php?y=KEY&g=5&u=Player") {
            return reply(200, R"({"ID":5,"Achievements":{
                "9":{"ID":9,"Title":"Nine","Description":"Do nine","BadgeName":"b9",
                     "DisplayOrder":2},
                "10":{"ID":10,"Title":"Ten","Description":"Do ten","BadgeName":"b10",
                      "DisplayOrder":1,"DateEarned":"2026-01-02 03:04:05"}}})");
        }
        if (target.starts_with("/API/")) {
            return reply(401, R"({"message":"Unauthenticated."})");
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
    OnlineAchievements store{
        {.folder = dir / "achievements",
         .dataDir = dir,
         .epic = {.legendary = stubLegendary(dir).string(),
                  .legendaryConfig = dir / "legendary-config",
                  .store = stores.base() + "/graphql"},
         .gog = {.auth = stores.base(),
                 .embed = stores.base(),
                 .content = stores.base(),
                 .api = stores.base(),
                 .gameplay = stores.base()},
         .retroLogin = [] {
             return std::optional<opensu::library::retro_achievements::Login>{};
         }}};
    const Game epic = gameOf(Source::Epic, "App");
    const Game gog = gameOf(Source::Gog, "7");
    expect(OnlineAchievements::serves(epic) && OnlineAchievements::serves(gog) &&
               !OnlineAchievements::serves(gameOf(Source::Rom, "x")),
           "an installed Epic or GOG game's achievements are its store's");

    const OnlineAchievements::Clock::time_point start{};
    store.ask(epic, 10min, start);
    store.ask(gog, 10min, start);
    expect(until([&] {
               return fs::exists(store.fileOf(epic)) && fs::exists(store.fileOf(gog));
           }),
           "both stores' answers are kept");
    expect(until([&] {
               store.service();
               return store.kept().get() == 2;
           }),
           "each list kept is told of");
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

void testRetro(const fs::path& dir) {
    using Login = opensu::library::retro_achievements::Login;
    constexpr std::int64_t when = 1767323045;
    FakeStores servers;
    fs::create_directories(dir);
    std::mutex mutex;
    std::optional<Login> login;
    const auto signIn = [&](std::optional<Login> next) {
        const std::scoped_lock lock{mutex};
        login = std::move(next);
    };
    OnlineAchievements online{{.folder = dir / "achievements",
                               .dataDir = dir,
                               .epic = {},
                               .retroLogin =
                                   [&] {
                                       const std::scoped_lock lock{mutex};
                                       return login;
                                   },
                               .retroServer = servers.base()}};
    Game rom = gameOf(Source::Rom, "gbc");
    rom.file = dir / "game.gbc";
    std::ofstream{rom.file} << "game";
    const fs::path file = dir / "game.achievements.json";
    const auto listOf = [&] {
        return opensu::achievements::readAchievements(file);
    };

    const OnlineAchievements::Clock::time_point start{};
    online.askRom(rom, file, 10min, start);
    signIn(Login{.user = "Player", .secret = "KEY", .kind = Login::Kind::WebKey});
    online.askRom(rom, file, 10min, start);
    expect(until([&] {
               return fs::exists(file);
           }),
           "a key alone reads a ROM's list, and asking while signed out does not hold it back");
    const std::vector<Achievement> byKey = listOf();
    expect(byKey.size() == 2 && byKey[0].id == "10" && byKey[0].unlocked == when &&
               byKey[1].id == "9" && !byKey[1].unlocked,
           "in the game's order, with what is unlocked and when");
    expect(byKey[0].picture == servers.base() + "/Badge/b10.png" &&
               byKey[0].lockedPicture == servers.base() + "/Badge/b10_lock.png",
           "with its pictures");

    signIn(Login{.user = "Player", .secret = "TOKEN", .kind = Login::Kind::Token});
    online.askRom(rom, file, 0min, start + 1min);
    expect(until([&] {
               const std::vector<Achievement> list = listOf();
               return list.size() == 2 && list[1].unlocked == 0;
           }),
           "the password's token alone reads it too");
    expect(listOf()[0].unlocked == when && listOf()[0].picture == "http://p/b10",
           "the time already known stays");

    const std::vector<Achievement> before = listOf();
    signIn(Login{.user = "Player", .secret = "WRONG", .kind = Login::Kind::WebKey});
    online.askRom(rom, file, 0min, start + 2min);
    Game unknown = rom;
    unknown.id = "rom:other";
    unknown.file = dir / "other.gbc";
    std::ofstream{unknown.file} << "other";
    online.askRom(unknown, dir / "other.achievements.json", 0min, start);
    std::this_thread::sleep_for(200ms);
    expect(listOf() == before, "a refused key leaves the list as it was");
    expect(!fs::exists(dir / "other.achievements.json"), "a ROM it does not know gets no list");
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
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "online-achievements"};
    testStores(scratch.path());
    testRetro(scratch.path() / "retro");
    testManifest();
    std::printf("online_achievements: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
