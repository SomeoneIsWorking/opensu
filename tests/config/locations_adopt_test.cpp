// Locations::adopt on scratch folders: a whole folder moves where the new one is missing, and
// where both exist the former's entries the new one lacks move in, the new one's own kept.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "check.hpp"
#include "config/locations.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using paintedwall::config::Locations;
using paintedwall::test::expect;

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file} << text;
}

std::string read(const fs::path& file) {
    std::ifstream in{file};
    return std::string{std::istreambuf_iterator<char>{in}, {}};
}

Locations under(const fs::path& root, const std::string& name) {
    return Locations{.configDir = root / "config" / name,
                     .dataDir = root / "data" / name,
                     .cacheDir = root / "cache" / name,
                     .runtimeDir = root / "runtime" / name,
                     .stateDir = root / "state" / name};
}

} // namespace

int main() try {
    const fs::path root = fs::path{PAINTEDWALL_TEST_SCRATCH} / "locations-adopt";
    fs::remove_all(root);
    const Locations former = under(root, "opensu");
    const Locations current = under(root, "paintedwall");
    write(former.configDir / "settings.json", "old settings");
    write(former.dataDir / "saves" / "snes" / "game.srm", "save");
    write(former.dataDir / "interface-themes" / "mine" / "theme.json", "player's theme");
    write(former.dataDir / "own-games.json", "old games");
    write(current.dataDir / "interface-themes" / "glass" / "theme.json", "shipped");
    write(current.dataDir / "own-games.json", "new games");
    write(former.runtimeDir / "instance.lock", "");

    current.adopt(former);

    expect(read(current.configDir / "settings.json") == "old settings" &&
               !fs::exists(former.configDir),
           "a folder with no new one moves whole");
    expect(read(current.dataDir / "saves" / "snes" / "game.srm") == "save",
           "an entry the new folder lacks moves in");
    expect(read(current.dataDir / "interface-themes" / "mine" / "theme.json") == "player's theme" &&
               read(current.dataDir / "interface-themes" / "glass" / "theme.json") == "shipped",
           "folders both have merge");
    expect(read(current.dataDir / "own-games.json") == "new games" &&
               read(former.dataDir / "own-games.json") == "old games",
           "the new folder's own entry wins, the former's left where it was");
    expect(fs::exists(former.runtimeDir / "instance.lock") && !fs::exists(current.runtimeDir),
           "per-login runtime files are left");
    current.adopt(former);
    expect(read(current.dataDir / "own-games.json") == "new games",
           "adopting again changes nothing");
    fs::remove_all(root);
    std::printf("locations_adopt: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
