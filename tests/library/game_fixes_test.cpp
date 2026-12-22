// The per-game fixes of openSU's own Wine build: what a launch gets, and the prefix's part once.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "launch/command.hpp"
#include "library/game_fixes.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
namespace game_fixes = opensu::library::game_fixes;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

constexpr const char* data = R"({
 "gog": {
  "default": {"environment": {"OPENSSL_ia32cap": "~0x20000000"}},
  "umu-1": {
   "arguments": ["-fullscreen -vulkan"], "cores": 4,
   "overrides": {"dsound": "n,b", "winegstreamer": ""},
   "verbs": ["vcrun2019", "verbs/xliveless.verb"],
   "registry": [{"key": "HKCU\\Software\\It's", "name": "Version", "type": "REG_SZ", "value": "win98"}],
   "replace": [["a.exe", "b.exe"]], "incomplete": "shutil.copy"}
 },
 "umu": {"umu-2": {"registry": [{"key": "HKLM\\Key", "wide": true}]}}
})";

/// A program that writes its name and arguments into `<prefix>/ran`, one call a line.
void recorder(const fs::path& path, const std::string& body = "") {
    fs::create_directories(path.parent_path());
    std::ofstream{path} << "#!/bin/sh\necho \"${0##*/} $*\" >>\"$WINEPREFIX/ran\"\n" << body;
    fs::permissions(path, fs::perms::owner_all);
}

std::string textOf(const fs::path& file) {
    std::ifstream in{file};
    return {std::istreambuf_iterator<char>{in}, {}};
}

int run(const std::vector<std::string>& command) {
    const std::vector<std::string> args{command.begin() + 1, command.end()};
    return opensu::launch::runCommand(command.front(), args, std::chrono::seconds{20}).value_or(-1);
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "game-fixes"};
    const fs::path root = scratch.path() / "wine-opensu-1";
    const fs::path fixes = root / "share/wine-opensu";
    expect(game_fixes::read(root, "gog", "umu-1", 8) == game_fixes::Fix{},
           "a runner without the data has no fixes");
    recorder(root / "bin/wine");
    recorder(root / "bin/wineserver");
    recorder(fixes / "winetricks");
    std::ofstream{fixes / "fixes.json"} << data;

    const game_fixes::Fix fix = game_fixes::read(root, "gog", "umu-1", 8);
    expect(fix.environment ==
               std::vector<std::string>{"OPENSSL_ia32cap=~0x20000000",
                                        "WINE_CPU_TOPOLOGY=4:0,1,2,3",
                                        "WINEDLLOVERRIDES=dsound=n,b;winegstreamer="},
           "the store's defaults, the cores and the DLL orders are the launch's environment");
    expect(fix.arguments == std::vector<std::string>{"-fullscreen", "-vulkan"},
           "an argument of two words is two");
    expect(fix.left == std::vector<std::string>{"start b.exe instead of a.exe", "shutil.copy"},
           "what is not applied is named");
    expect(game_fixes::read(root, "gog", "umu-1", 4).environment.size() == 2,
           "a limit the machine does not exceed sets nothing");
    expect(game_fixes::read(root, "", "umu-0", 8) == game_fixes::Fix{}, "an unknown game has none");

    const fs::path prefix = scratch.path() / "prefix";
    fs::create_directories(prefix);
    std::string failure;
    std::vector<std::string> command;
    expect(game_fixes::applyOnce(root, prefix, "umu-1", fix.setup, command, failure) &&
               run(command) == 0,
           "the prefix's part runs");
    expect(textOf(prefix / "ran") ==
               "winetricks --unattended vcrun2019\n"
               "winetricks --unattended " +
                   (fixes / "verbs/xliveless.verb").string() +
                   "\n"
                   "wine reg add HKCU\\Software\\It's /f /v Version /t REG_SZ /d win98\n"
                   "wineserver -k\nwineserver -w\n",
           "its verbs, then its registry, and nothing of Wine is left running");
    command.clear();
    expect(game_fixes::applyOnce(root, prefix, "umu-1", fix.setup, command, failure) &&
               command.empty(),
           "once");

    recorder(fixes / "winetricks", "exit 1\n");
    const std::string changed = game_fixes::read(root, "gog", "umu-1", 8).setup + "true\n";
    expect(game_fixes::applyOnce(root, prefix, "umu-1", changed, command, failure) &&
               run(command) != 0,
           "a changed fix runs again, and says when it fails");
    command.clear();
    expect(game_fixes::applyOnce(root, prefix, "umu-1", changed, command, failure) &&
               !command.empty(),
           "a failed one is tried again");
    std::printf("game_fixes: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
