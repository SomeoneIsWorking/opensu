// Add to Applications over real files: which games start on their own, the bundle written for each
// way to start, its script run against a stand-in launcher, and what is never written over.
#include "library/mac_app_entry.hpp"
#include "library/mac_bundle.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "check.hpp"
#include "launch/command.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu::library;
using opensu::test::expect;

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream out{file, std::ios::binary};
    out << text;
}

std::string read(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

/// A Mac game fumarole installed under `dir`, whose launcher writes down how it was started.
Game installed(const fs::path& dir) {
    const fs::path launcher = dir / "it's a launcher";
    write(launcher, "#!/bin/sh\necho \"$PWD|$MODE|$*\" > '" + (dir / "started").string() + "'\n");
    fs::permissions(launcher, fs::perms::owner_all);
    Game game;
    game.id = "steam:960090";
    game.sourceId = "960090";
    game.title = "Bloons: TD 6";
    game.installed = true;
    game.fromFumarole = true;
    game.installFolder = dir / "install";
    game.launch = LaunchSpec{.program = launcher.string(),
                             .args = {"launch", "960090", "--os", "macos"},
                             .workingDirectory = dir / "install",
                             .environment = {"MODE=a 'quoted' $value"}};
    write(dir / "install" / "Bloons.app" / "Contents" / "Info.plist",
          "<key>CFBundleIconFile</key><string>Player</string>");
    write(dir / "install" / "Bloons.app" / "Contents" / "Resources" / "Player.icns", "icon");
    return game;
}

void whatStartsAlone(const fs::path& dir) {
    const Game game = installed(dir);
    expect(startsStandalone(game), "a Mac game fumarole installed starts on its own");
    Game wine = game;
    wine.windowsInstall = true;
    expect(!startsStandalone(wine), "a Windows build needs openSU's Wine");
    Game rom = game;
    rom.source = Source::Rom;
    expect(!startsStandalone(rom), "a ROM needs openSU's runner");
    Game client = game;
    client.fromFumarole = false;
    expect(!startsStandalone(client), "the Steam client's game needs the client");
    Game gone = game;
    gone.installed = false;
    expect(!startsStandalone(gone), "nothing to start before it is installed");
}

void standaloneEntry(const fs::path& dir) {
    const Game game = installed(dir);
    expect(appIconOf(game).filename() == "Player.icns", "the icon is the game's own app's");
    MacAppEntries entries{dir / "Applications", "/A/openSU.app/Contents/MacOS/opensu",
                          dir / "logs"};
    entries.read();
    expect(entries.available() && !entries.startOf(game.id), "no entry yet");
    expect(entries.add(game, EntryStart::Standalone, "icon").empty(), "the entry is written");
    const fs::path bundle = dir / "Applications" / "Bloons- TD 6.app";
    const MacBundle written{bundle};
    expect(written.title() == "Bloons: TD 6" && read(written.iconFile()) == "icon",
           "it has the game's name and icon");
    expect(entries.startOf(game.id) == EntryStart::Standalone, "and starts on its own");
    expect(read(written.executable()).find("--play") == std::string::npos,
           "with no openSU in its script");
    expect(opensu::launch::runCommand(written.executable().string(), {},
                                      std::chrono::seconds{20}) == 0,
           "its script runs");
    expect(read(dir / "started") == fs::canonical(dir / "install").string() +
                                        "|a 'quoted' $value|launch 960090 --os macos\n",
           "as the game's own launch: its folder, environment and arguments");
}

void openSuEntry(const fs::path& dir) {
    Game game = installed(dir);
    MacAppEntries entries{dir / "Applications", "/A/openSU.app/Contents/MacOS/opensu",
                          dir / "logs"};
    expect(entries.add(game, EntryStart::Standalone, {}).empty() &&
               entries.add(game, EntryStart::InOpenSu, {}).empty() &&
               entries.startOf(game.id) == EntryStart::InOpenSu,
           "adding again changes how it starts");
    const MacBundle bundle{dir / "Applications" / "Bloons- TD 6.app"};
    const std::string script = read(bundle.executable());
    expect(script.find("--play 'steam:960090' --running") != std::string::npos &&
               script.find("open -a '/A/openSU.app' --args --play 'steam:960090'") !=
                   std::string::npos,
           "an openSU that runs is asked first, else one is started");
    game.title = "Bloons";
    expect(entries.add(game, EntryStart::InOpenSu, {}).empty() && !fs::exists(bundle.root()) &&
               fs::exists(dir / "Applications" / "Bloons.app"),
           "a renamed game's entry moves with its name");
    expect(entries.remove(game.id).empty() && !entries.startOf(game.id) &&
               !fs::exists(dir / "Applications" / "Bloons.app"),
           "and it can be removed");
}

void othersAreLeftAlone(const fs::path& dir) {
    const Game game = installed(dir);
    const fs::path other = dir / "Applications" / "Bloons- TD 6.app" / "Contents" / "Info.plist";
    write(other, "<key>CFBundleName</key><string>Someone's</string>");
    MacAppEntries entries{dir / "Applications", "/A/openSU.app/Contents/MacOS/opensu",
                          dir / "logs"};
    expect(!entries.add(game, EntryStart::Standalone, {}).empty() &&
               read(other).find("Someone's") != std::string::npos,
           "an app openSU did not write is never replaced");
    Game odd = game;
    odd.id = "own:a&b<c";
    odd.title = "Odd";
    expect(entries.add(odd, EntryStart::InOpenSu, {}).empty() &&
               entries.startOf(odd.id) == EntryStart::InOpenSu,
           "an id the plist must escape is found again");
    expect(!MacAppEntries({}, {}, {}).available(), "no folder, no entries");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "mac-app-entry"};
    whatStartsAlone(scratch.path() / "alone");
    standaloneEntry(scratch.path() / "standalone");
    openSuEntry(scratch.path() / "opensu");
    othersAreLeftAlone(scratch.path() / "others");
    std::puts("mac_app_entry: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
