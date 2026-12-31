// Mods from files a player gives: they land where the game looks, a bad one leaves nothing behind,
// and what openSU did not put there is never touched.
#include "port/mod_shelf.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "port/messages.hpp"
#include "support/scratch_dir.hpp"
#include "support/zip_fixture.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
namespace port = opensu::port;
using opensu::test::expect;
using opensu::test::zipfixture::buildZip;
using opensu::test::zipfixture::FixtureEntry;

void put(const fs::path& file, const std::string& bytes) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << bytes;
}

std::string textOf(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

struct Rig {
    opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "mod-shelf"};
    fs::path mods{scratch.path() / "game/mods"};
    port::ModShelf shelf{
        port::readModRules(R"({"mods": 1, "folder": {"in": "data", "path": "game/mods"},
            "files": [".pak"], "folders": {"about": "mod.json", "name": "name",
            "version": "version"}})"),
        mods, scratch.path() / "kept/mods.json"};

    fs::path zip(const std::string& name, const std::vector<FixtureEntry>& entries) const {
        fs::path file = scratch.path() / name;
        put(file, buildZip(entries));
        return file;
    }
    void install(const fs::path& file) const {
        shelf.install(shelf.look(file));
    }
    /// Why `file` is not taken; empty when it is.
    std::string refusal(const fs::path& file) const {
        try {
            install(file);
        } catch (const port::Broken& why) {
            return why.what();
        }
        return {};
    }
};

FixtureEntry entry(std::string name, std::string bytes) {
    return {std::move(name), std::move(bytes), true, {}};
}

void installsUpdatesAndRemoves() {
    const Rig rig;
    rig.install(rig.zip("big.zip", {entry("Big/mod.json", R"({"name": "Big", "version": 1})"),
                                    entry("Big/old.txt", "old"), entry("readme.txt", "hello")}));
    expect(rig.shelf.mods().size() == 1 && rig.shelf.mods()[0].name == "Big" &&
               rig.shelf.mods()[0].ours,
           "a mod in a folder of the archive is there under its name");
    expect(!fs::exists(rig.mods / "readme.txt"), "what lies beside the mod is left out");
    put(rig.mods / "Big/settings.ini", "mine");
    port::ModOffer update =
        rig.shelf.look(rig.zip("big2.zip", {entry("Big/mod.json", R"({"name": "Big"})"),
                                            entry("Big/data/new.txt", "new")}));
    expect(update.parts.at(0).replaces && update.parts.at(0).mod.name == "Big",
           "the next version says it replaces the mod");
    update.origin = port::ModOrigin{.site = "gamebanana", .mod = "5", .file = "9"};
    rig.shelf.install(update);
    expect(rig.shelf.mods().at(0).origin == update.origin, "where a mod came from is remembered");
    expect(!fs::exists(rig.mods / "Big/old.txt") && textOf(rig.mods / "Big/data/new.txt") == "new",
           "an update takes the former version's files away");
    rig.shelf.remove("Big");
    expect(rig.shelf.mods().empty() && textOf(rig.mods / "Big/settings.ini") == "mine",
           "removing it leaves what openSU did not put there");
}

void takesFilesAndFlatArchives() {
    const Rig rig;
    put(rig.scratch.path() / "Skies.PAK", "sky");
    rig.install(rig.scratch.path() / "Skies.PAK");
    rig.install(rig.zip("Flat.zip", {entry("mod.json", "{}")}));
    rig.install(rig.zip("wrapped.zip", {entry("x/one.pak", "1"), entry("x/two.pak", "2")}));
    expect(fs::exists(rig.mods / "Flat/mod.json"), "an archive that is the mod is named by itself");
    expect(rig.shelf.mods().size() == 4, "one-file mods come alone or in an archive");
}

void leavesOthersAlone() {
    const Rig rig;
    put(rig.mods / "Mine/mod.json", R"({"name": "Mine"})");
    const fs::path same = rig.zip("Mine.zip", {entry("Mine/mod.json", "{}")});
    expect(!rig.refusal(same).empty() &&
               textOf(rig.mods / "Mine/mod.json") == R"({"name": "Mine"})",
           "a mod the player put there by hand is not replaced");
    bool kept = false;
    try {
        rig.shelf.remove("Mine");
    } catch (const port::Broken&) {
        kept = true;
    }
    expect(kept && fs::exists(rig.mods / "Mine/mod.json"), "nor removed");
}

void refusesBadArchives() {
    const Rig rig;
    expect(!rig.refusal(
                   rig.zip("up.zip", {entry("m/mod.json", "{}"), entry("m/../../../out.txt", "x")}))
                   .empty() &&
               !fs::exists(rig.scratch.path() / "out.txt"),
           "nothing is written outside the mods' folder");
    expect(!rig.refusal(rig.zip("none.zip", {entry("photo.png", "x")})).empty(),
           "an archive without a mod is refused");
    expect(!rig.refusal(rig.zip("hidden.zip",
                                {entry("m/mod.json", "{}"), entry("m/art.png", "\x7f"
                                                                               "ELF....")}))
                .empty(),
           "a program under another name is refused");
    expect(rig.shelf.mods().empty() && (!fs::exists(rig.mods) || fs::is_empty(rig.mods)),
           "a refused mod leaves nothing behind");
    expect(rig.shelf.look(rig.zip("code.zip", {entry("m/mod.json", "{}"), entry("m/a.dll", "MZ")}))
                   .programs.size() == 1,
           "a mod that brings a program is known before it is installed");
}

} // namespace

void removesWhatTheGameUnpacked() {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "mod-shelf-unpacked"};
    const fs::path mods = scratch.path() / "mods";
    const port::ModShelf shelf{
        port::readModRules(R"({"mods": 1, "folder": {"in": "data", "path": "game/mods"},
            "files": [".zip", ".7z"], "unpacked": true})"),
        mods, scratch.path() / "list.json"};
    put(scratch.path() / "Costumes 1.2.7z", "packed");
    put(mods / "Mine/files/a", "the player's");
    shelf.install(shelf.look(scratch.path() / "Costumes 1.2.7z"));
    put(mods / "Costumes 1.2/files/hero", "unpacked by the game");
    expect(shelf.mods().size() == 1, "the archive and its folder are one mod");
    shelf.remove("Costumes 1.2.7z");
    expect(!fs::exists(mods / "Costumes 1.2") && !fs::exists(mods / "Costumes 1.2.7z"),
           "a removed mod is gone from the game too");
    expect(fs::exists(mods / "Mine/files/a"), "and the player's own stays");
    shelf.install(shelf.look(scratch.path() / "Costumes 1.2.7z"));
    put(mods / "Costumes 1.2/files/hero", "in use");
    shelf.remove("Costumes 1.2.7z", port::GameNow::Runs);
    expect(fs::exists(mods / "Costumes 1.2/files/hero") && shelf.mods().empty(),
           "a running game keeps the files it plays with");
    shelf.install(shelf.look(scratch.path() / "Costumes 1.2.7z"));
    expect(shelf.mods().size() == 1, "and the mod can come back");
    put(scratch.path() / "Mine.zip", "packed");
    bool refused = false;
    try {
        static_cast<void>(shelf.look(scratch.path() / "Mine.zip"));
    } catch (const port::Broken&) {
        refused = true;
    }
    expect(refused, "an archive that would unpack over the player's own is refused");
}

int main() {
    installsUpdatesAndRemoves();
    removesWhatTheGameUnpacked();
    takesFilesAndFlatArchives();
    leavesOthersAlone();
    refusesBadArchives();
    return 0;
}
