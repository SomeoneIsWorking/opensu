// How a game takes mods, read from the example port's own file and from ones that would put a mod
// where it does not belong.
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "port/messages.hpp"
#include "port/mod_rules.hpp"
#include "ui/check.hpp"

namespace {

namespace port = opensu::port;
using opensu::test::expect;

void exampleSaysWhereItsModsGo() {
    std::ifstream file{OPENSU_EXAMPLE_MODS};
    const std::string text{std::istreambuf_iterator<char>{file}, {}};
    const port::ModRules rules = port::readModRules(text);
    const port::ModPlaces places{
        .data = "/data", .config = "/config", .program = "/games/crossing"};
    expect(port::modsFolder(rules, places) == "/games/crossing/crossing/mods",
           "its mods lie beside the program");
    expect(rules.folders && rules.folders->file == "mod.json", "a mod is known by its file");
}

/// Whether a description with `folder` and `kinds` is refused.
bool refused(const std::string& folder, const std::string& kinds) {
    try {
        static_cast<void>(
            port::readModRules(R"({"mods": 1, "folder": )" + folder + ", " + kinds + "}"));
    } catch (const port::Broken&) {
        return true;
    }
    return false;
}

void nothingLeavesTheFolder() {
    const std::string sound = R"({"in": "data", "path": "game/mods"})";
    const std::string packs = R"("files": [".o2r"])";
    expect(!refused(sound, packs), "a sound description is read");
    expect(refused(R"({"in": "data", "path": "../.ssh"})", packs), "no folder above");
    expect(refused(R"({"in": "data", "path": "/etc"})", packs), "no whole path");
    expect(refused(R"({"in": "data", "path": ""})", packs), "not the player's whole data folder");
    expect(refused(R"({"in": "home", "path": "mods"})", packs), "no folder it does not know");
    expect(refused(sound, R"("folders": {"about": "../mod.json"})"), "no file outside the mod");
    expect(refused(sound, R"("files": ["o2r"])"), "an ending has its dot");
    expect(refused(sound, R"("restart": true)"), "it says what a mod is");
}

} // namespace

int main() {
    exampleSaysWhereItsModsGo();
    nothingLeavesTheFolder();
    return 0;
}
