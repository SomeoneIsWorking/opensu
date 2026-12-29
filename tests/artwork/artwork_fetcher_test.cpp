// The fetcher against a local server standing in for Steam's CDN and libretro-thumbnails.
#include "artwork_fetcher.hpp"
#include "artwork_store.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "arcade_names.hpp"
#include "lucent/http.h"
#include "support/steamgriddb_server.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::artwork::ArtworkFetcher;
using opensu::artwork::ArtworkStore;
using opensu::artwork::Fetched;
using opensu::artwork::Stage;
using opensu::library::Game;
using opensu::library::Source;
using opensu::library::roms::NameDb;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

Game game(Source source, std::string id, std::string sourceId, std::string key = {}) {
    Game out;
    out.id = std::move(id);
    out.title = out.id;
    out.source = source;
    out.sourceId = std::move(sourceId);
    out.artworkKey = std::move(key);
    return out;
}

/// The fake sources' stand-in for libretro-thumbnails' GitHub repositories.
opensu::artwork::LibretroMirror mirrorAt(const std::string& base) {
    return {.api = base + "/gh-api", .raw = base + "/gh-raw"};
}

std::string read(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

std::vector<Fetched> waitFor(ArtworkFetcher& fetcher) {
    std::vector<Fetched> all;
    for (int i = 0; i < 500 && !(fetcher.idle() && i > 0); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    for (Fetched& item : fetcher.take()) {
        if (item.saved) {
            all.push_back(std::move(item));
        }
    }
    return all;
}

// A listing in the real format, with the size and CRC-32 the test pins it by.
constexpr std::string_view arcadeDat =
    "clrmamepro (\n\tname \"Fixture\"\n)\n\n"
    "game (\n\tname \"Street Fighter II: The World Warrior (World 910522)\"\n\tyear \"1991\"\n"
    "\trom ( name sf2.zip size 3551819 crc B62D0BC7 )\n)\n";
constexpr opensu::artwork::DatPin arcadePin{"fbneo-split/FBNeo - Arcade Games.dat", 162,
                                            0x209290d5};

class FakeSources {
  public:
    FakeSources()
        : server_{lucent::http::ServerOptions{}, [this](const lucent::http::Request& request) {
                      return answer(request);
                  }} {
        expect(server_.start(), "the fake server starts");
    }

    [[nodiscard]] std::string base() const {
        return "http://127.0.0.1:" + std::to_string(server_.port());
    }
    /// Lets the held download of steam:777 answer.
    void release() {
        {
            const std::lock_guard lock{mutex_};
            released_ = true;
        }
        released_changed_.notify_all();
    }
    [[nodiscard]] std::vector<std::string> asked() const {
        const std::lock_guard lock{mutex_};
        return asked_;
    }

  private:
    lucent::http::Response answer(const lucent::http::Request& request) {
        const std::string path{request.path()};
        {
            const std::lock_guard lock{mutex_};
            asked_.push_back(path);
        }
        if (path == "/steam/777/library_600x900.jpg") {
            std::unique_lock lock{mutex_};
            released_changed_.wait(lock, [this] {
                return released_;
            });
            return lucent::http::Response::binary(200, "OK", "image/jpeg", "slow cover");
        }
        if (path == "/steam/440/header.jpg") {
            return lucent::http::Response::binary(200, "OK", "image/jpeg", "steam header");
        }
        if (path == "/epic/tall.jpg") {
            return lucent::http::Response::binary(200, "OK", "image/jpeg", "epic tall");
        }
        if (path == "/gogdb/1001") {
            return lucent::http::Response::json(
                200, "OK",
                R"({"game":{"vertical_cover":{"url_format":")" + base() +
                    R"(/gogimg/abc{formatter}.{ext}?namespace=gamesdb"}}})");
        }
        if (path == "/gogdb/1005") {
            return lucent::http::Response::json(
                200, "OK",
                R"({"game":{"background":{"url_format":")" + base() +
                    R"(/gogimg/bg{formatter}.{ext}"},"logo":{"url_format":")" + base() +
                    R"(/gogimg/mark{formatter}.{ext}"}}})");
        }
        if (path == "/gogimg/bg.jpg") {
            return lucent::http::Response::binary(200, "OK", "image/jpeg", "gog hero");
        }
        if (path == "/gogimg/mark.png") {
            return lucent::http::Response::binary(200, "OK", "image/png", "gog logo");
        }
        if (path == "/assets/steam/apps/4249140/abc/hero.jpg") {
            return lucent::http::Response::binary(200, "OK", "image/jpeg", "steam hero");
        }
        if (path == "/assets/steam/apps/4249140/abc/hero_2x.jpg") {
            return lucent::http::Response::binary(200, "OK", "image/jpeg", "large steam hero");
        }
        if (path == "/steam/4249140/logo.png") {
            return lucent::http::Response::binary(200, "OK", "image/png", "steam logo");
        }
        if (path == "/gogimg/abc_glx_vertical_cover.jpg") {
            return lucent::http::Response::binary(200, "OK", "image/jpeg", "gog portrait");
        }
        if (path == "/gogdb/1002") {
            return lucent::http::Response::json(200, "OK", R"({"game":{}})");
        }
        if (path == "/gogtile/def_196.jpg") {
            return lucent::http::Response::binary(200, "OK", "image/jpeg", "gog tile");
        }
        if (path == std::string{"/ldb/"} +
                        std::string{opensu::library::roms::libretroDatabaseRevision} +
                        "/metadat/fbneo-split/FBNeo%20-%20Arcade%20Games.dat") {
            return lucent::http::Response::text(200, "OK", std::string{arcadeDat});
        }
        if (path == "/libretro/Nintendo%20-%20GameCube/Named_Boxarts/") {
            return lucent::http::Response::text(
                200, "OK",
                R"(<a href="Super%20Mario%20Sunshine%20(USA).png">x</a>)"
                R"(<a href="Super%20Mario%20Sunshine%20(Europe).png">x</a>)");
        }
        if (path == "/libretro/Nintendo%20-%20GameCube/Named_Boxarts/"
                    "Super%20Mario%20Sunshine%20(USA).png") {
            return lucent::http::Response::binary(200, "OK", "image/png", "sunshine box");
        }
        if (path == "/libretro/MAME/Named_Boxarts/") {
            return lucent::http::Response::text(
                200, "OK",
                R"(<a href="Street%20Fighter%20II_%20The%20World%20Warrior%20(Japan%20911210).png">x</a>)"
                R"(<a href="Street%20Fighter%20II_%20The%20World%20Warrior%20(World%20910522).png">x</a>)");
        }
        if (path == "/libretro/MAME/Named_Boxarts/"
                    "Street%20Fighter%20II_%20The%20World%20Warrior%20(World%20910522).png") {
            return lucent::http::Response::binary(200, "OK", "image/png", "sf2 flyer");
        }
        if (path == "/store/api/storesearch/") {
            return lucent::http::Response::json(
                200, "OK",
                R"({"items":[{"type":"app","id":4249140,"name":"Dino Crisis\u2122 2"},)"
                R"({"type":"app","id":1,"name":"Dino Crisis 2 Soundtrack"}]})");
        }
        if (path == "/items") {
            return lucent::http::Response::json(
                200, "OK",
                R"({"response":{"store_items":[{"appid":4249140,"success":1,"name":"Dino Crisis 2",)"
                R"("assets":{"asset_url_format":"steam/apps/4249140/abc/${FILENAME}?t=1",)"
                R"("library_capsule":"small.jpg","library_capsule_2x":"large.jpg",)"
                R"("library_hero":"hero.jpg","library_hero_2x":"hero_2x.jpg",)"
                R"("header":"head.jpg"}}]}})");
        }
        if (path == "/assets/steam/apps/4249140/abc/large.jpg") {
            return lucent::http::Response::binary(200, "OK", "image/jpeg", "hashed portrait");
        }
        if (path == "/libretro/Nintendo%20-%20GameCube/Named_Boxarts/"
                    "Super%20Mario%20Sunshine%20(Europe).png") {
            return lucent::http::Response::binary(200, "OK", "image/png", "europe box");
        }
        if (path.starts_with("/libretro/") && path.ends_with("/Named_Boxarts/")) {
            return lucent::http::Response::text(200, "OK", "");
        }
        // libretro-thumbnails' GitHub mirror: SNES box art only there, a symlink to its sibling.
        const std::string snes =
            "/gh-api/Nintendo_-_Super_Nintendo_Entertainment_System/git/trees/";
        if (path == snes + "master:Named_Boxarts") {
            return lucent::http::Response::json(
                200, "OK",
                R"({"tree":[{"path":"Super Metroid (Japan, USA) (En,Ja).png","type":"blob"},)"
                R"({"path":"Super Metroid (USA).png","type":"blob"},)"
                R"({"path":"extra","type":"tree"}]})");
        }
        const std::string snesRaw =
            "/gh-raw/Nintendo_-_Super_Nintendo_Entertainment_System/master/Named_Boxarts/";
        if (path == snesRaw + "Super%20Metroid%20(USA).png") {
            return lucent::http::Response::text(200, "OK",
                                                "Super Metroid (Japan, USA) (En,Ja).png");
        }
        if (path == snesRaw + "Super%20Metroid%20(Japan,%20USA)%20(En,Ja).png") {
            return lucent::http::Response::binary(200, "OK", "image/png", "\x89PNG metroid box");
        }
        if (path.starts_with("/gh-api/") && path.ends_with("/git/trees/master:Named_Boxarts")) {
            return lucent::http::Response::json(200, "OK", R"({"tree":[]})");
        }
        return lucent::http::Response::text(404, "Not Found", "");
    }

    mutable std::mutex mutex_;
    std::condition_variable released_changed_;
    bool released_{false};
    std::vector<std::string> asked_;
    lucent::http::Server server_;
};

void testFetches(const fs::path& root) {
    FakeSources sources;
    ArtworkStore store{root};
    Game epic = game(Source::Epic, "epic:Owned", "Owned");
    epic.artworkUrl = sources.base() + "/epic/tall.jpg";
    Game gogPortrait = game(Source::Gog, "gog:1001", "1001");
    Game gogTile = game(Source::Gog, "gog:1002", "1002");
    gogTile.artworkUrl = sources.base() + "/gogtile/def";
    const std::vector<Game> games{
        game(Source::Steam, "steam:440", "440"),
        game(Source::Rom, "rom:sunshine", "gc", "Super Mario Sunshine"),
        game(Source::Rom, "rom:nothing", "gc", "No Such Game (USA)"),
        game(Source::Rom, "rom:switch", "switch", "Xenoblade Chronicles 2"),
        epic,
        gogPortrait,
        gogTile,
        game(Source::Gog, "gog:1003", "1003"),
        game(Source::Rom, "rom:metroid", "snes", "Super Metroid (USA)"),
    };
    {
        ArtworkFetcher fetcher{store,
                               {.libretro = sources.base() + "/libretro",
                                .steam = sources.base() + "/steam",
                                .gogdb = sources.base() + "/gogdb",
                                .libretroMirror = mirrorAt(sources.base())}};
        fetcher.request(games);
        const std::vector<Fetched> fetched = waitFor(fetcher);
        expect(fetched.size() == 6, "the Steam, Epic and GOG games and the matched ROMs arrive");
        expect(read(store.pathFor(games[8])) == "\x89PNG metroid box",
               "a ROM libretro's server lists nothing for gets its box art from GitHub, through "
               "the symlink its title names");
        expect(read(store.pathFor(games[4])) == "epic tall",
               "an Epic game gets its key image from its URL");
        expect(read(store.pathFor(games[5])) == "gog portrait",
               "a GOG game gets the portrait cover gamesdb names");
        expect(read(store.pathFor(games[6])) == "gog tile",
               "a GOG game gamesdb has no cover for gets its library tile");
        expect(fs::exists(store.pathFor(games[7]).string() + ".missed"),
               "a GOG game with no cover anywhere is noted as a miss");
        expect(read(store.pathFor(games[0])) == "steam header",
               "a Steam game without a portrait gets its store header");
        expect(read(store.pathFor(games[1])) == "sunshine box",
               "a ROM gets the box art its title matches, USA first");
        expect(fs::exists(store.pathFor(games[2]).string() + ".missed"),
               "a ROM the listing lacks is noted as a miss");
        expect(store.pathFor(games[3]).empty(), "a system libretro lacks has no source");
    }

    std::vector<Game> again = games;
    store.apply(again);
    expect(again[0].artwork == store.pathFor(games[0]) && again[2].artwork.empty(),
           "the next start reads downloaded art from the store");
    const auto now = ArtworkStore::Clock::now();
    expect(!store.wanted(again[0], false, now) && !store.wanted(again[2], false, now) &&
               !store.wanted(again[7], false, now),
           "neither a kept image nor a recent miss is asked for again");
    expect(store.index("gc", now).has_value(), "the listing is kept for the next run");
    expect(store.index("snes", now).has_value(), "a listing from GitHub is kept too");

    fs::last_write_time(root / "libretro" / "snes.txt",
                        fs::file_time_type::clock::now() - std::chrono::days{60});
    const std::string nowhere = sources.base() + "/nowhere";
    const auto old = opensu::artwork::boxArtNames(
        std::stop_token{}, opensu::net::WebClient{}, store,
        *opensu::library::roms::systemByKey("snes"), nowhere, {.api = nowhere, .raw = nowhere});
    expect(!store.index("snes", now) && old && old->size() == 2,
           "an old listing serves while neither place can be read");
}

void testArcadeNames(const fs::path& root) {
    FakeSources sources;
    ArtworkStore store{root / "artwork"};
    const NameDb names = NameDb::under(root);
    expect(arcadeDat.size() == arcadePin.size, "the fixture is the size it is pinned at");
    const std::vector<Game> games{game(Source::Rom, "rom:sf2", "arcade", "sf2")};
    {
        ArtworkFetcher fetcher{store,
                               {.libretro = sources.base() + "/libretro",
                                .libretroDatabase = sources.base() + "/ldb",
                                .arcadeDats = {arcadePin},
                                .libretroMirror = mirrorAt(sources.base())},
                               names};
        fetcher.request(games);
        const std::vector<Fetched> fetched = waitFor(fetcher);
        expect(std::ranges::any_of(fetched,
                                   [](const Fetched& item) {
                                       return item.kind == Fetched::Kind::Names;
                                   }),
               "the arcade names arrive");
    }
    expect(names.cached() &&
               names.load().at("sf2") == "Street Fighter II: The World Warrior (World 910522)",
           "the listing is kept parsed");
    {
        ArtworkFetcher fetcher{store,
                               {.libretro = sources.base() + "/libretro",
                                .libretroDatabase = sources.base() + "/ldb",
                                .arcadeDats = {arcadePin},
                                .libretroMirror = mirrorAt(sources.base())},
                               names};
        fetcher.request(games);
        expect(waitFor(fetcher).empty(), "kept names are not fetched again");
    }

    // A listing that differs from its pin is refused and nothing is kept.
    const NameDb refused = NameDb::under(root / "refused");
    ArtworkFetcher fetcher{store,
                           {.libretro = sources.base() + "/libretro",
                            .libretroDatabase = sources.base() + "/ldb",
                            .arcadeDats = {{arcadePin.path, arcadePin.size, 1}},
                            .libretroMirror = mirrorAt(sources.base())},
                           refused};
    fetcher.request(games);
    expect(waitFor(fetcher).empty() && !refused.cached(), "a listing off its pin is not kept");
}

void testArcadeBoxArt(const fs::path& root) {
    FakeSources sources;
    ArtworkStore store{root};
    const Game sf2 = game(Source::Rom, "rom:sf2", "arcade",
                          "Street Fighter II: The World Warrior (World 910522)");
    ArtworkFetcher fetcher{
        store,
        {.libretro = sources.base() + "/libretro", .libretroMirror = mirrorAt(sources.base())}};
    fetcher.request({sf2});
    expect(waitFor(fetcher).size() == 1 && read(store.pathFor(sf2)) == "sf2 flyer",
           "an arcade game gets the MAME box art its listed description names");
}

void testUnreachable(const fs::path& root) {
    ArtworkStore store{root};
    // Port 9 is discard; nothing listens on loopback there.
    ArtworkFetcher fetcher{store,
                           {.libretro = "http://127.0.0.1:9/libretro",
                            .steam = "http://127.0.0.1:9/steam",
                            .libretroMirror = {.api = "http://127.0.0.1:9/gh-api",
                                               .raw = "http://127.0.0.1:9/gh-raw"}}};
    const Game steam = game(Source::Steam, "steam:1", "1");
    fetcher.request({steam, game(Source::Steam, "steam:2", "2")});
    expect(waitFor(fetcher).empty(), "nothing arrives from a source that cannot be reached");
    expect(!fs::exists(store.pathFor(steam).string() + ".missed"),
           "an unreachable source is not a miss, so the next run asks again");
}

void testOwnGames(const fs::path& root) {
    FakeSources sources;
    ArtworkStore store{root};
    const std::string base = sources.base();
    ArtworkFetcher fetcher{store,
                           {.libretro = base + "/libretro",
                            .steam = base + "/steam",
                            .steamItems = base + "/items",
                            .steamAssets = base + "/assets/",
                            .libretroMirror = mirrorAt(base)}};
    const auto own = [](const std::string& id, std::string title, std::string key = {}) {
        Game out = game(Source::Own, "own:" + id, id, std::move(key));
        out.title = std::move(title);
        return out;
    };

    const Game matched = own("1", "Dino Crisis 2", "4249140");
    fetcher.request({matched});
    expect(waitFor(fetcher).size() == 1 && read(store.pathFor(matched)) == "hashed portrait",
           "an app the plain CDN paths 404 for shows the art GetItems names");

    const Game titled = own("2", "DINO CRISIS 2");
    fetcher.request({titled});
    expect(waitFor(fetcher).empty() && fs::exists(store.pathFor(titled).string() + ".missed"),
           "a game with no Steam app on record takes no Steam app's art by its title");

    const Game boxed = own("4", "Super Mario Sunshine");
    fetcher.request({boxed});
    expect(waitFor(fetcher).size() == 1 && read(store.pathFor(boxed)) == "sunshine box",
           "with no Steam match, box art of exactly the title comes from any system's listing");

    const Game weak = own("5", "Sunshine");
    fetcher.request({weak});
    expect(waitFor(fetcher).empty(), "a one-word title is too weak for box art");

    Game picked = own("6", "Anything At All");
    picked.boxArt = "gc/Super Mario Sunshine (Europe)";
    fetcher.request({picked});
    expect(waitFor(fetcher).size() == 1 && read(store.pathFor(picked)) == "europe box",
           "a picked box art is fetched whatever the title");

    Game folderNamed = own("7", "Another Name");
    folderNamed.boxArt = "gamecube/Super Mario Sunshine (Europe)";
    fetcher.request({folderNamed});
    expect(waitFor(fetcher).size() == 1 && read(store.pathFor(folderNamed)) == "europe box",
           "box art names its system as a ROM folder of it is named");

    Game retitled = titled;
    retitled.title = "Dino Crisis 3";
    expect(store.pathFor(retitled) != store.pathFor(titled),
           "another title looks again rather than keeping the old cover");
}

void testNamedArt(const fs::path& root) {
    using opensu::artwork::WideArt;
    using opensu::artwork::WidePicture;
    const std::string key = "0123456789abcdef0123456789abcdef";
    FakeSources sources;
    opensu::test::SteamGridDbServer grids{key};
    grids.putGame("Not Asked By Title", 77, {"sunshine.png", "named cover"});
    grids.putWide("heroes/game/77", {"hero.png", "named hero", 1920, 620});
    grids.putWide("logos/game/77", {"logo.png", "named logo", 640, 200});
    opensu::artwork::SteamGridDb gridDb{grids.api()};
    const ArtworkStore store{root};
    const std::string base = sources.base();
    ArtworkFetcher fetcher{store,
                           {.libretro = base + "/libretro",
                            .steam = base + "/steam",
                            .steamItems = base + "/items",
                            .steamAssets = base + "/assets/",
                            .libretroMirror = mirrorAt(base)},
                           {},
                           &gridDb};
    Game steam = game(Source::Own, "own:1", "1");
    steam.title = "A Port";
    steam.boxArt = "steam/4249140/Dino Crisis 2";
    fetcher.request({steam}, WideArt::Standard);
    waitFor(fetcher);
    expect(read(store.pathFor(steam)) == "hashed portrait" &&
               read(store.wideFor(steam, WidePicture::Hero)) == "steam hero" &&
               read(store.wideFor(steam, WidePicture::Logo)) == "steam logo",
           "a Steam app a shortcut names gives the cover, the wide picture and the logo");

    std::vector<Game> named{game(Source::Own, "own:2", "2")};
    named[0].title = "Super Mario Sunshine";
    named[0].boxArt = "steamgriddb/77";
    fetcher.request(named, WideArt::Standard);
    waitFor(fetcher);
    store.apply(named);
    expect(read(named[0].artwork) == "sunshine box",
           "without the key a SteamGridDB game's cover is found by title");
    gridDb.setKey(key);
    fetcher.request(named, WideArt::Standard);
    const std::vector<Fetched> arrived = waitFor(fetcher);
    expect(!arrived.empty() && read(arrived.front().artwork) == "named cover",
           "and with the key the named game's takes its place");
    named[0].artwork.clear();
    store.apply(named);
    expect(read(named[0].artwork) == "named cover" && read(named[0].artworkWide) == "named hero" &&
               read(named[0].logo) == "named logo",
           "with its wide picture and logo");
}

template <class Ready> bool eventually(const Ready& ready) {
    for (int i = 0; i < 500; ++i) {
        if (ready()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    return false;
}

void testWideArt(const fs::path& root) {
    using opensu::artwork::WideArt;
    using opensu::artwork::WidePicture;
    const std::string key = "0123456789abcdef0123456789abcdef";
    FakeSources sources;
    opensu::test::SteamGridDbServer grids{key};
    grids.putTitle("Super Metroid", 3);
    grids.putWide("heroes/game/3", {"metroid.png", "metroid hero", 1920, 620});
    opensu::artwork::SteamGridDb gridDb{grids.api()};
    const ArtworkStore store{root};
    std::vector<Game> games{
        game(Source::Steam, "steam:4249140", "4249140"),
        game(Source::Gog, "gog:1005", "1005"),
        game(Source::Rom, "rom:metroid", "snes", "Super Metroid (USA)"),
        // The Steam game again, as an added copy matched to it.
        game(Source::Own, "own:dino", "dino", "4249140"),
    };
    for (Game& each : games) {
        each.artwork = "/covers/its-own.jpg";
    }
    ArtworkFetcher fetcher{store,
                           {.steam = sources.base() + "/steam",
                            .gogdb = sources.base() + "/gogdb",
                            .steamItems = sources.base() + "/items",
                            .steamAssets = sources.base() + "/assets/"},
                           {},
                           &gridDb};
    fetcher.request(games);
    expect(waitFor(fetcher).empty() && sources.asked().empty(),
           "a style without wide art asks for none");

    fetcher.request(games, WideArt::Standard);
    const std::vector<Fetched> fetched = waitFor(fetcher);
    expect(fetched.size() == 3 && std::ranges::all_of(fetched,
                                                      [](const Fetched& each) {
                                                          return each.kind == Fetched::Kind::Wide;
                                                      }),
           "each game a store has art of, and none for a ROM without the key");
    expect(read(store.wideFor(games[0], WidePicture::Hero)) == "steam hero" &&
               read(store.wideFor(games[0], WidePicture::Logo)) == "steam logo",
           "a Steam game takes the hero GetItems names and the logo beside its app");
    expect(store.wideFor(games[3], WidePicture::Hero) == store.wideFor(games[0], WidePicture::Hero),
           "a copy matched to the app shares them");
    expect(read(fetched[1].artwork) == "gog hero" && read(fetched[1].logo) == "gog logo",
           "a GOG game takes gamesdb's background and logo whole");

    gridDb.setKey(key);
    fetcher.request(games, WideArt::Standard);
    expect(waitFor(fetcher).size() == 1 &&
               read(store.wideFor(games[2], WidePicture::Hero)) == "metroid hero",
           "with the key a ROM's comes from SteamGridDB");
    const auto now = ArtworkStore::Clock::now();
    expect(!store.wantsWide(games[2], WidePicture::Logo, true, now),
           "a logo nobody has is not asked for again");
    store.apply(games);
    expect(games[2].artworkWide == store.wideFor(games[2], WidePicture::Hero) &&
               games[2].logo.empty() && games[2].artwork == "/covers/its-own.jpg",
           "the next start reads what was kept");
}

void testLargeWideArtAndAMissWithoutTheKey(const fs::path& root) {
    using opensu::artwork::WideArt;
    using opensu::artwork::WidePicture;
    FakeSources sources;
    const ArtworkStore store{root};
    Game steam = game(Source::Steam, "steam:4249140", "4249140");
    Game gog = game(Source::Gog, "gog:1002", "1002");
    steam.artwork = gog.artwork = "/covers/its-own.jpg";
    ArtworkFetcher fetcher{store,
                           {.steam = sources.base() + "/steam",
                            .gogdb = sources.base() + "/gogdb",
                            .steamItems = sources.base() + "/items",
                            .steamAssets = sources.base() + "/assets/"}};
    fetcher.request({steam, gog}, WideArt::Large);
    expect(waitFor(fetcher).size() == 1 &&
               read(store.wideFor(steam, WidePicture::Hero)) == "large steam hero",
           "a large screen takes the larger hero");
    const auto now = ArtworkStore::Clock::now();
    expect(!store.wantsWide(gog, WidePicture::Hero, false, now) &&
               store.wantsWide(gog, WidePicture::Hero, true, now),
           "what the stores lack is asked for once more when a key is there");
}

void testStages(const fs::path& root) {
    FakeSources sources;
    ArtworkStore store{root};
    const std::vector<Game> games{game(Source::Steam, "steam:777", "777"),
                                  game(Source::Steam, "steam:440", "440"),
                                  game(Source::Steam, "steam:404", "404")};
    ArtworkFetcher fetcher{store, {.steam = sources.base() + "/steam"}};
    expect(fetcher.stageOf("steam:777") == Stage::None, "a game not asked for is in no stage");
    fetcher.request(games);
    expect(eventually([&] {
               return fetcher.stageOf("steam:777") == Stage::Downloading;
           }),
           "the game being fetched is downloading");
    expect(fetcher.stageOf("steam:440") == Stage::Queued &&
               fetcher.stageOf("steam:404") == Stage::Queued,
           "the games behind it are queued");
    expect(fetcher.pendingGames().size() == 3, "every game queued or downloading is pending");

    fetcher.prioritize({"steam:404"});
    sources.release();
    expect(eventually([&] {
               return fetcher.idle();
           }),
           "the queue drains");
    expect(fetcher.pendingGames().empty() && fetcher.stageOf("steam:404") == Stage::None,
           "a finished or missed game is in no stage");
    std::vector<Fetched> arrived = fetcher.take();
    expect(arrived.size() == 3, "every game settles, saved or not");
    expect(arrived[1].id == "steam:404" && !arrived[1].saved && arrived[1].artwork.empty(),
           "a prioritised game goes next, and its confirmed miss settles it with no art");
    expect(arrived[0].id == "steam:777" && arrived[0].saved && arrived[2].saved,
           "the others arrive with their files");
}

// Art that arrives after the catalog was read is on disk but not in the catalog's games; every
// shelf built later has to pick it up from the store.
void testShelfPicksUpLateArtwork(const fs::path& root) {
    ArtworkStore store{root};
    const Game worms = game(Source::Gog, "gog:1421309312", "1421309312");
    std::vector<opensu::library::ShelfItem> shelf{worms};
    store.apply(shelf);
    expect(std::get<Game>(shelf[0]).artwork.empty(), "a game with no file has no art");

    fs::create_directories(store.pathFor(worms).parent_path());
    std::ofstream{store.pathFor(worms)} << "x";
    shelf = {worms};
    store.apply(shelf);
    expect(std::get<Game>(shelf[0]).artwork == store.pathFor(worms),
           "a shelf built after the download carries the game's art");
}

// Another openSU's game run by an emulator this device keeps the icon of shows that icon.
void testRemoteRunnerIcon(const fs::path& root) {
    ArtworkStore store{root};
    Game ben = game(Source::Remote, "lan:desk:rom:ben10", "ben10");
    ben.remote.runner = "PCSX2";
    ben.remote.runnerId = "pcsx2";
    ben.remote.option = "PCSX2";
    fs::create_directories(store.runnerIconFor("pcsx2").parent_path());
    std::ofstream{store.runnerIconFor("pcsx2")} << "x";
    std::vector<Game> games{ben};
    store.apply(games);
    expect(games[0].runnerIcon == store.runnerIconFor("pcsx2"),
           "a remote game carries this device's icon of the emulator that runs it there");
    ben.remote.option = "AetherSX2";
    games = {ben};
    store.apply(games);
    expect(games[0].runnerIcon.empty(), "but not for another way to run it there");
}

} // namespace

int main() try {
    try {
        const fs::path root = fs::temp_directory_path() / "opensu-artwork-test";
        fs::remove_all(root);
        testFetches(root / "fetch");
        testArcadeNames(root / "names");
        testArcadeBoxArt(root / "arcade");
        testUnreachable(root / "offline");
        testNamedArt(root / "named");
        testOwnGames(root / "own");
        testWideArt(root / "wide");
        testLargeWideArtAndAMissWithoutTheKey(root / "large");
        testStages(root / "stages");
        testShelfPicksUpLateArtwork(root / "late");
        testRemoteRunnerIcon(root / "remote");
        fs::remove_all(root);
        std::printf("artwork_fetcher: all checks passed\n");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: unhandled exception: %s\n", error.what());
        return 1;
    }
} catch (...) {
    return opensu::test::escaped();
}
