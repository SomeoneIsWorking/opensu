// A Windows build from GOG's content system: installed, gone on with after a stop, updated by the
// pieces that changed, and repaired, against a made-up GOG on loopback.
#include "library/gog_download.hpp"
#include "support/gog_content_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {

namespace fs = std::filesystem;
using opensu::library::InstallProgress;
using opensu::library::RequestStopped;
using opensu::library::gog::Auth;
using opensu::library::gog::ContentDownload;
using opensu::library::gog::Installed;
using opensu::library::gog::Paths;
using opensu::library::gog::Token;
using opensu::library::gog::TokenStore;
using opensu::test::GogContentServer;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

std::string slurp(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

/// `size` bytes that differ by `seed`, no piece like another.
std::string bytes(std::size_t size, unsigned seed) {
    std::string text;
    while (text.size() < size) {
        seed = seed * 1103515245U + 12345U;
        text.push_back(static_cast<char>(seed >> 16U));
    }
    return text;
}

struct Fixture {
    explicit Fixture(const fs::path& dir)
        : store{TokenStore::under(dir)}, auth{store, server.endpoints(), web},
          paths{Paths::under(dir / "data")},
          download{{.web = web, .auth = auth, .paths = paths, .workers = 3}},
          root{dir / "games" / "7"} {
        fs::create_directories(dir);
        store.save(Token{"ACCESS-1", "REFRESH-1", "4242", 4'000'000'000});
    }

    GogContentServer server{"7"};
    opensu::net::WebClient web;
    TokenStore store;
    Auth auth;
    Paths paths;
    ContentDownload download;
    fs::path root;
    const ContentDownload::Report quiet = [](const InstallProgress&) {
    };
};

void testInstallAndUpdate(const fs::path& dir) {
    Fixture fixture{dir};
    const std::string big = bytes(5500, 1);
    fixture.server.offer("one",
                         {{"Game.exe", "the program"},
                          {"Data\\Big.pak", big},
                          {"data\\old.txt", "goes away"},
                          {"empty.txt", ""}},
                         {{"Data/a.txt", "first small"}, {"DATA/b.txt", "second small"}},
                         "Saves/Slots");
    fixture.server.refuse(2);
    InstallProgress last;
    const Installed one =
        fixture.download.install({}, "7", fixture.root, [&last](const InstallProgress& progress) {
            last = progress;
        });
    const fs::path game = fixture.root / "Made Up";
    expect(one.path == game && one.platform == "windows" && one.build == "one",
           "the install is where GOG names it, with its build");
    expect(slurp(game / "Game.exe") == "the program" && slurp(game / "Data/Big.pak") == big,
           "files of one piece and of several are whole");
    expect(slurp(game / "Data/a.txt") == "first small" &&
               slurp(game / "Data/b.txt") == "second small" &&
               slurp(game / "Data/old.txt") == "goes away" && !fs::exists(game / "data"),
           "files in the container are cut out, and a folder spelt in other case is the same one");
    expect(fs::exists(game / "empty.txt") && fs::file_size(game / "empty.txt") == 0 &&
               fs::is_directory(game / "Saves/Slots"),
           "empty files and folders are made");
    expect(slurp(game / "DOSBOX/dosbox.exe") == "a shared part",
           "a shared part that belongs in the game's folder is there");
    expect(!fs::exists(game / "other.txt"),
           "another language, DLC, 32-bit files and machine-wide installers are left out");
    expect(last.fraction == 1.0 && last.transfer.done == last.transfer.total &&
               last.transfer.total > 0,
           "the progress ends at the whole");
    expect(fixture.server.addressesGiven() > 2, "an address GOG no longer takes is asked for anew");

    std::string changed = big;
    changed[2500] = static_cast<char>(changed[2500] + 1);
    fixture.server.offer("two",
                         {{"Game.exe", "the program"},
                          {"Data\\Big.pak", changed},
                          {"new.txt", "came"},
                          {"empty.txt", ""}},
                         {{"Data/a.txt", "first small"}, {"DATA/b.txt", "second small"}});
    const Installed two = fixture.download.update({}, "7", one, fixture.quiet);
    expect(two.build == "two" && two.path == game && slurp(game / "Data/Big.pak") == changed &&
               slurp(game / "new.txt") == "came",
           "an update brings the new build");
    expect(fixture.server.piecesSent() == 2, "only the pieces that changed are fetched");
    expect(!fs::exists(game / "Data/old.txt"), "a file the new build lacks is deleted");
    std::ofstream{game / "mine.sav"} << "the player's";

    // With no list kept, as for an install gogdl made, the files themselves are read.
    fs::remove(fixture.paths.fileList("7"));
    std::ofstream{game / "Game.exe"} << "a broken one";
    fixture.server.offer("two", {{"Game.exe", "the program"},
                                 {"Data\\Big.pak", changed},
                                 {"new.txt", "came"},
                                 {"empty.txt", ""}});
    (void)fixture.download.update({}, "7", two, fixture.quiet);
    expect(slurp(game / "Game.exe") == "the program" && fixture.server.piecesSent() == 1,
           "a damaged file is mended by its own pieces");
    expect(slurp(game / "mine.sav") == "the player's", "a file GOG never listed is left alone");
}

void testStopAndGoOn(const fs::path& dir) {
    Fixture fixture{dir};
    const std::string big = bytes(60'000, 2);
    fixture.server.offer("one", {{"big.pak", big}});
    std::stop_source stop;
    bool stopped = false;
    // Every piece waits on a refusal first, so the stop comes with work left.
    fixture.server.refuse(5);
    try {
        (void)fixture.download.install(stop.get_token(), "7", fixture.root,
                                       [&stop](const InstallProgress&) {
                                           stop.request_stop();
                                       });
    } catch (const RequestStopped&) {
        stopped = true;
    }
    expect(stopped, "a stop ends the install");
    const std::size_t before = fixture.server.piecesSent();
    const Installed done = fixture.download.install({}, "7", fixture.root, fixture.quiet);
    expect(slurp(done.path / "big.pak") == big, "the next run finishes the files");
    expect(before < 61 && fixture.server.piecesSent() <= 61 + 3,
           "what was there is not fetched again");
}

void testRefusals(const fs::path& dir) {
    Fixture fixture{dir};
    fixture.server.offer("one", {{"../outside.txt", "no"}});
    std::string why;
    try {
        (void)fixture.download.install({}, "7", fixture.root, fixture.quiet);
    } catch (const std::runtime_error& error) {
        why = error.what();
    }
    expect(why.find("outside the game's folder") != std::string::npos &&
               !fs::exists(fixture.root.parent_path() / "outside.txt"),
           "a list that leaves the game's folder is refused");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "gog-download"};
    testInstallAndUpdate(scratch.path() / "install");
    testStopAndGoOn(scratch.path() / "stop");
    testRefusals(scratch.path() / "refuse");
    std::printf("gog_download: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
