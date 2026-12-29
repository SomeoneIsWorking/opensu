// A GOG game's saves synced with a stand-in GOG: its folders found in the prefix without regard to
// case, files given and taken with the older ones backed up, a deletion carried both ways, a change
// on both sides left for the player, a damaged download that touches nothing, and a copy of what
// the cloud loses.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "library/gog_cloud.hpp"
#include "library/gog_token.hpp"
#include "save_sync/gog_cloud_store.hpp"
#include "support/loopback_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
namespace gog = opensu::library::gog;
using namespace std::chrono_literals;
using opensu::save_sync::StoreCloud;
using opensu::test::reply;
using Standing = opensu::save_sync::TargetSaves::Standing;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

class StandInGog {
  public:
    StandInGog()
        : server_{[this](const lucent::http::Request& request) {
              return answer(request);
          }} {
    }

    [[nodiscard]] std::string base() const {
        return server_.base();
    }
    [[nodiscard]] std::size_t held() const {
        const std::lock_guard lock{mutex_};
        return files_.size();
    }
    [[nodiscard]] int writes() const {
        const std::lock_guard lock{mutex_};
        return writes_;
    }
    void damageDownloads(bool damaged) {
        const std::lock_guard lock{mutex_};
        damaged_ = damaged;
    }

  private:
    struct File {
        std::string packed;
        std::string md5;
        std::string written;
    };

    lucent::http::Response answer(const lucent::http::Request& request) {
        const std::lock_guard lock{mutex_};
        const std::string target{request.target};
        if (target == "/components/galaxy_client/clients/GAME?component_version=2.0.45") {
            return reply(200, R"({"content":{"Windows":{"cloudStorage":{"enabled":true,
                "locations":[{"name":"saves","location":"<?SAVED_GAMES?>/Studio\\Quest"},
                             {"name":"config","location":"<?INSTALL?>/Config"}]}}}})");
        }
        if (target == "/products/7/os/windows/builds?generation=2") {
            return reply(200, R"({"items":[{"build_id":"1","branch":null,"link":")" + base() +
                                  R"(/manifest"}]})");
        }
        if (target == "/manifest") {
            return reply(200, R"({"clientId":"GAME","clientSecret":"KEY"})");
        }
        if (target.starts_with("/token?client_id=GAME&client_secret=KEY&")) {
            return reply(200, R"({"access_token":"FOR-GAME","refresh_token":"OTHER",
                                  "expires_in":3600,"user_id":"42"})");
        }
        const std::string root = "/v1/42/GAME";
        if (!target.starts_with(root) ||
            request.header("Authorization").value_or("") != "Bearer FOR-GAME") {
            return reply(403, "");
        }
        return storage(request, target.substr(root.size()));
    }

    lucent::http::Response storage(const lucent::http::Request& request, const std::string& name) {
        if (name.empty()) {
            nlohmann::json list = nlohmann::json::array();
            for (const auto& [path, file] : files_) {
                list.push_back({{"name", path},
                                {"hash", file.md5},
                                {"last_modified", file.written},
                                {"bytes", file.packed.size()}});
            }
            return files_.empty() ? reply(404, "") : reply(200, list.dump());
        }
        std::string path = name.substr(1);
        for (std::size_t at = path.find("%20"); at != std::string::npos; at = path.find("%20")) {
            path.replace(at, 3, " ");
        }
        if (request.method == "PUT") {
            ++writes_;
            files_[path] =
                File{.packed = request.body,
                     .md5 = std::string{request.header("Etag").value_or("")},
                     .written = std::string{
                         request.header("X-Object-Meta-LocalLastModified").value_or("")}};
            return reply(200, "");
        }
        if (request.method == "DELETE") {
            return reply(files_.erase(path) == 1 ? 204 : 404, "");
        }
        const auto found = files_.find(path);
        return found == files_.end()
                   ? reply(404, "")
                   : reply(200, damaged_ ? found->second.packed + "x" : found->second.packed);
    }

    mutable std::mutex mutex_;
    std::map<std::string, File> files_;
    int writes_{0};
    bool damaged_{false};
    opensu::test::LoopbackServer server_;
};

void put(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}

std::string textOf(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

/// One PC the game is installed on.
class Pc {
  public:
    Pc(const fs::path& dir, const std::string& base) : dir_{dir} {
        gog::TokenStore::under(dir).save({"ACCESS", "REFRESH", "42", 4'000'000'000});
        put(dir / "Quest/goggame-7.info", R"({"clientId":"GAME"})");
        // Wine made these folders with its own spelling.
        fs::create_directories(dir / "prefix/drive_c/users/steamuser/Saved Games/studio");
        game_.source = opensu::library::Source::Gog;
        game_.id = "gog:7";
        game_.sourceId = "7";
        game_.title = "Quest";
        game_.installed = true;
        game_.windowsInstall = true;
        game_.cloudSaves = true;
        game_.installFolder = dir / "Quest";
        game_.winePrefix = dir / "prefix";
        cloud_ = std::make_unique<StoreCloud>(StoreCloud::Setup{
            .store = std::make_unique<opensu::save_sync::GogCloudStore>(
                dir,
                gog::Endpoints{
                    .auth = base, .content = base, .remoteConfig = base, .cloudStorage = base}),
            .recordFile = dir / "gog-saves.json",
            .backups = dir,
            .changed = [] {
            }});
    }

    [[nodiscard]] fs::path saves() const {
        return dir_ / "prefix/drive_c/users/steamuser/Saved Games/studio/Quest";
    }
    [[nodiscard]] fs::path config() const {
        return dir_ / "Quest/Config";
    }
    [[nodiscard]] const opensu::library::Game& game() const {
        return game_;
    }
    [[nodiscard]] StoreCloud& cloud() {
        return *cloud_;
    }
    /// What was kept of the saves here, and with `cloud` of those in the cloud.
    [[nodiscard]] std::vector<fs::path> backups(bool cloud = false) const {
        const fs::path folder = dir_ / "save-backups/gog/7" / (cloud ? "cloud" : "");
        std::vector<fs::path> kept;
        if (fs::is_directory(folder)) {
            for (const fs::directory_entry& each : fs::directory_iterator{folder}) {
                if (each.path().filename() != "cloud") {
                    kept.push_back(each.path());
                }
            }
        }
        return kept;
    }

    Standing sync() {
        const std::uint64_t ticket = cloud_->prepare(game_);
        for (int tries = 0; tries < 1000 && !cloud_->prepared(ticket); ++tries) {
            std::this_thread::sleep_for(10ms);
        }
        expect(cloud_->prepared(ticket), "a sync ends");
        return standing();
    }
    [[nodiscard]] Standing standing() const {
        const auto found = cloud_->standing(game_.id);
        if (!found) {
            expect(false, "a game asked about has a standing");
            return Standing::Failed;
        }
        return found->standing;
    }
    void keep(bool theirs) {
        cloud_->keep(game_, theirs);
        for (int tries = 0; tries < 1000 && cloud_->busy(game_.id); ++tries) {
            std::this_thread::sleep_for(10ms);
        }
    }

  private:
    fs::path dir_;
    opensu::library::Game game_;
    std::unique_ptr<StoreCloud> cloud_;
};

void syncs(const fs::path& dir) {
    StandInGog server;
    Pc desk{dir / "desk", server.base()};
    Pc sofa{dir / "sofa", server.base()};
    expect(desk.cloud().serves(desk.game()), "an installed Windows build with cloud saves");

    expect(desk.sync() == Standing::InSync && server.held() == 0, "nothing anywhere is in sync");
    put(desk.saves() / "slot 1.sav", "one");
    put(desk.config() / "keys.ini", "wasd");
    const auto written = fs::last_write_time(desk.saves() / "slot 1.sav");
    expect(desk.sync() == Standing::InSync && server.held() == 2, "the first saves go up");
    expect(desk.sync() == Standing::InSync && server.writes() == 2, "and only once");

    expect(sofa.sync() == Standing::InSync && textOf(sofa.saves() / "slot 1.sav") == "one" &&
               textOf(sofa.config() / "keys.ini") == "wasd",
           "another PC takes them, in the folder Wine spelt its way");
    expect(std::chrono::abs(fs::last_write_time(sofa.saves() / "slot 1.sav") - written) < 1s,
           "with the time they were written");
    expect(sofa.backups().empty(), "nothing was there to back up");

    put(sofa.saves() / "slot 1.sav", "two");
    fs::remove(sofa.config() / "keys.ini");
    expect(sofa.sync() == Standing::InSync && server.held() == 1 && server.writes() == 3,
           "a change goes up and a deletion with it");
    expect(desk.sync() == Standing::InSync && textOf(desk.saves() / "slot 1.sav") == "two" &&
               !fs::exists(desk.config() / "keys.ini") && desk.backups().size() == 1,
           "both reach the first PC, its own saves backed up");

    put(desk.saves() / "slot 1.sav", "desk");
    put(sofa.saves() / "slot 1.sav", "sofa");
    expect(desk.sync() == Standing::InSync, "the first change goes up");
    expect(sofa.sync() == Standing::Conflict && textOf(sofa.saves() / "slot 1.sav") == "sofa",
           "a change on both sides is the player's to settle");
    server.damageDownloads(true);
    sofa.keep(true);
    expect(sofa.standing() == Standing::Failed && textOf(sofa.saves() / "slot 1.sav") == "sofa",
           "a damaged download replaces nothing");
    server.damageDownloads(false);
    sofa.keep(true);
    expect(textOf(sofa.saves() / "slot 1.sav") == "desk" && sofa.sync() == Standing::InSync,
           "the cloud's, once picked, are here");
}

/// Two PCs that each have saves when the sync first runs on them.
void firstTime(const fs::path& dir) {
    StandInGog server;
    Pc desk{dir / "desk", server.base()};
    Pc sofa{dir / "sofa", server.base()};
    put(desk.saves() / "slot 1.sav", "a hundred hours");
    put(sofa.saves() / "slot 1.sav", "a new game");
    expect(desk.sync() == Standing::InSync && desk.backups(true).empty(),
           "an empty cloud has nothing to keep");
    expect(sofa.sync() == Standing::Conflict && server.writes() == 1 &&
               textOf(sofa.saves() / "slot 1.sav") == "a new game",
           "saves on both sides that never met are asked about, not guessed at");

    server.damageDownloads(true);
    sofa.keep(false);
    expect(sofa.standing() == Standing::Failed && server.writes() == 1 &&
               sofa.backups(true).empty(),
           "the cloud's are not replaced without a copy of them");
    server.damageDownloads(false);
    sofa.keep(false);
    const std::vector<fs::path> kept = sofa.backups(true);
    expect(sofa.standing() == Standing::InSync && kept.size() == 1 &&
               textOf(kept.front() / "saves/slot 1.sav") == "a hundred hours",
           "the wrong pick can be undone: what the cloud held is kept");

    put(sofa.saves() / "slot 1.sav", "played on");
    expect(sofa.sync() == Standing::InSync && sofa.backups(true).size() == 1,
           "after that, saves given from here are not copied each time");
    expect(desk.sync() == Standing::InSync && desk.backups().size() == 1 &&
               textOf(desk.backups().front() / "saves/slot 1.sav") == "a hundred hours",
           "and the other PC keeps its own when it takes them");
}

void folders(const fs::path& dir) {
    const fs::path user = dir / "p/drive_c/users/steamuser";
    fs::create_directories(user / "Documents");
    expect(gog::windowsUserFolder(dir / "p") == user, "Proton's user");
    expect(gog::windowsUserFolder(dir / "none").empty(), "a prefix not made yet has none");
    expect(gog::folderOf("<?DOCUMENTS?>/My Games", "/g", user) == user / "Documents/My Games",
           "a folder of the player's");
    expect(gog::folderOf("<?DOCUMENTS?>/../..", "/g", user).empty(), "one that leads out");
    expect(gog::folderOf("<?ELSEWHERE?>/x", "/g", user).empty(), "a variable GOG never named");
    expect(
        gog::cloudLocationsIn(R"({"content":{"Windows":{"cloudStorage":{"enabled":false}}}})", "C")
            .empty(),
        "a game without cloud saves");
    const auto own = gog::cloudLocationsIn(
        R"({"content":{"Windows":{"cloudStorage":{"enabled":true,"locations":[]}}}})", "C");
    expect(own.size() == 1 && own[0].name == "__default" &&
               own[0].place.find("/C/Storage/") != std::string::npos,
           "one that keeps them in Galaxy's own folder");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "gog-cloud"};
    folders(scratch.path() / "folders");
    syncs(scratch.path() / "syncs");
    firstTime(scratch.path() / "first");
    std::printf("gog_cloud: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
