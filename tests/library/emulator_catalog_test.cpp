// The emulator catalog: the shipped file parses into entries the search can use, and a malformed
// file is refused with where it is wrong.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "config/config.hpp"
#include "library/emulator_catalog.hpp"
#include "library/emulators.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu::library::roms;
namespace config = opensu::config;
using opensu::test::expect;
using opensu::test::need;

void shippedCatalogParses() {
    const EmulatorCatalog catalog = EmulatorCatalog::shipped(OPENSU_ASSETS_DIR, "/home/p");
    expect(catalog.entries().size() >= 10, "the shipped catalog lists the emulators");
    const EmulatorEntry* found = catalog.find("pcsx2");
    expect(found != nullptr, "PCSX2 is listed");
    const EmulatorEntry& pcsx2 = *found;
    expect(pcsx2.name == "PCSX2" && pcsx2.serves("ps2") && pcsx2.release &&
               pcsx2.release->downloads == "https://github.com/PCSX2/pcsx2/releases/download/",
           "with its systems and its official release host");
    expect(pcsx2.config == "/home/p/.config/PCSX2", "~ in a config path is the home folder");
    const EmulatorEntry* dolphin = catalog.findByName("Dolphin");
    expect(dolphin != nullptr && !dolphin->release &&
               dolphin->launchers.front().flatpak == "org.DolphinEmu.dolphin-emu",
           "an emulator without an official AppImage is found, never downloaded");
    expect(dolphin->data == "/home/p/.local/share/dolphin-emu" &&
               dolphin->dataOf(true) ==
                   "/home/p/.var/app/org.DolphinEmu.dolphin-emu/data/dolphin-emu" &&
               pcsx2.data.empty(),
           "a data folder apart from the settings has its Flatpak twin");
    const EmulatorEntry* shad = catalog.find("shadps4");
    expect(shad != nullptr && shad->launchers.size() == 2, "an emulator may start two ways");
    expect(shad->release && shad->release->asset.ends_with("\\.zip$") &&
               !shad->release->member.empty(),
           "a release that ships its AppImage in a zip names it");
    for (const EmulatorEntry& entry : catalog.entries()) {
        expect((entry.launchers.empty() == entry.builtIn()) && !entry.systems.empty(),
               "every entry is usable: launchers, or a core built in");
        expect(!entry.release || entry.release->downloads.starts_with("https://"),
               "every download is HTTPS from the project's own host");
    }
    const EmulatorEntry* dolphinCore = catalog.find("dolphin-core");
    expect(dolphinCore != nullptr && dolphinCore->systemFiles &&
               dolphinCore->systemFiles->into == "dolphin-emu/Sys" &&
               dolphinCore->systemFiles->folder.ends_with("/Data/Sys"),
           "the built-in Dolphin pins its Sys folder");
    const EmulatorEntry* lrps2 = catalog.find("pcsx2-core");
    expect(lrps2 != nullptr && std::ranges::any_of(lrps2->coreOptions,
                                                   [](const CoreOption& o) {
                                                       return o.key ==
                                                                  "pcsx2_shared_memory_cards" &&
                                                              o.value == "disabled";
                                                   }),
           "LRPS2 keeps a card per game in the saves folder");
    const EmulatorEntry* mgba = catalog.find("mgba-core");
    expect(mgba != nullptr && mgba->name == "mGBA (libretro)" && mgba->core == "mgba_libretro" &&
               mgba->serves("gb") && mgba->serves("gbc") && mgba->serves("gba") &&
               mgba->launchers.empty() && mgba->downloadable(),
           "a built-in emulator names its core and is downloadable");
    expect(mgba->release &&
               mgba->release->api.find("/SomeoneIsWorking/mgba/releases/tags/") !=
                   std::string::npos &&
               mgba->release->sha256.size() == 64 && mgba->links == std::vector<std::string>{"gba"},
           "mGBA comes from the fork's pinned release, checked against its pinned SHA-256, and "
           "links GBA players");
    expect(mgba->release.value_or(ReleaseSource{}).library.size() == 64 && mgba->libraries &&
               mgba->libraries->sha256.size() == 5 && !mgba->libraries->tag.empty(),
           "and each build's library inside its zip is pinned, under the release's tag");
    expect(catalog.find("mgba-link-core") == nullptr, "there is one mGBA core");
    expect(catalog.find("mgba") != nullptr && !catalog.find("mgba")->builtIn(),
           "the standalone mGBA stays beside it");
    for (const char* id :
         {"fbneo-core", "fbalpha2012-core", "mame2003-plus-core", "mame2010-core", "mame-core"}) {
        const EmulatorEntry* arcade = catalog.find(id);
        expect(arcade != nullptr && arcade->builtIn() && arcade->serves("arcade") &&
                   !arcade->romsets.empty(),
               "each arcade core is built in and names its romset listings");
    }
    const std::optional<ReleaseSource>& mameListing = catalog.find("mame-core")->romsets.release;
    expect(catalog.find("fbneo-core")->romsets.files.size() == 2 &&
               mameListing.value_or(ReleaseSource{}).downloads ==
                   "https://github.com/mamedev/mame/releases/download/",
           "FinalBurn Neo's arcade and Neo Geo listings, MAME's from its release");
    expect(catalog.find("mgba-core")->romsets.empty(), "a console core has no romset listing");
}

void coreReleasePerBuild() {
    constexpr std::string_view catalog =
        R"({"emulators":[{"id":"a","name":"A","systems":["arcade"],"core":"fbneo_libretro",
            "release":{"api":"https://h/api","downloads":"https://h/dl/",
                       "assets":{"android-arm64-v8a":"^a-arm64\\.zip$"}}}]})";
    std::string error;
    const std::optional<EmulatorCatalog> named =
        EmulatorCatalog::parse(catalog, "/h", error, "android-arm64-v8a");
    expect(named && named->find("a")->release.value_or(ReleaseSource{}).asset == "^a-arm64\\.zip$",
           "a build the core's release names takes its asset");
    const std::optional<EmulatorCatalog> other =
        EmulatorCatalog::parse(catalog, "/h", error, "linux-x86_64");
    expect(other && other->find("a") != nullptr && !other->find("a")->release,
           "every other build takes the buildbot's core");
    expect(!EmulatorCatalog::parse(
               R"({"emulators":[{"id":"a","name":"A","systems":["arcade"],
                   "core":"fbneo_libretro","release":{"api":"https://h/api",
                   "downloads":"https://h/dl/","asset":"x"}}]})",
               "/h", error) &&
               error.find("by build") != std::string::npos,
           "a core's release without assets by build is refused");
    const std::string pin(64, 'a');
    const std::string pinned =
        R"({"emulators":[{"id":"a","name":"A","systems":["gb","gba"],"core":"mgba_libretro",
            "links":["gba"],
            "release":{"api":"https://h/api","downloads":"https://h/dl/",
                       "assets":{"linux-x86_64":"^a\\.zip$"},
                       "sha256":{"linux-x86_64":")" +
        pin + R"("}}}]})";
    const std::optional<EmulatorCatalog> withPin =
        EmulatorCatalog::parse(pinned, "/h", error, "linux-x86_64");
    expect(withPin && withPin->find("a")->release.value_or(ReleaseSource{}).sha256 == pin &&
               withPin->find("a")->links == std::vector<std::string>{"gba"},
           "a core's release pins each asset's SHA-256 by build, and the core links GBA");
    for (const std::string& bad :
         {std::string{R"("sha256":{"linux-x86_64":"ABC"})"}, std::string{R"("sha256":{})"}}) {
        expect(!EmulatorCatalog::parse(
                   R"({"emulators":[{"id":"a","name":"A","systems":["gb"],"core":"mgba_libretro",
                       "release":{"api":"https://h/api","downloads":"https://h/dl/",
                       "assets":{"linux-x86_64":"x"},)" +
                       bad + "}}]}",
                   "/h", error),
               "a pin that is not a SHA-256 of every asset is refused");
    }
    expect(!EmulatorCatalog::parse(
               R"({"emulators":[{"id":"a","name":"A","systems":["gba"],"core":"mgba_libretro",
                   "links":["gba"]}]})",
               "/h", error) &&
               error.find("release") != std::string::npos,
           "a buildbot core does not link");
    expect(!EmulatorCatalog::parse(
               R"({"emulators":[{"id":"a","name":"A","systems":["gb"],"core":"mgba_libretro",
                   "links":["gba"],"release":{"api":"https://h/api","downloads":"https://h/dl/",
                   "assets":{"linux-x86_64":"x"}}}]})",
               "/h", error) &&
               error.find("does not run") != std::string::npos,
           "nor links a system it does not run");

    std::ifstream shipped{std::filesystem::path{OPENSU_ASSETS_DIR} / "emulators.json",
                          std::ios::binary};
    const std::string body{std::istreambuf_iterator<char>{shipped},
                           std::istreambuf_iterator<char>{}};
    const std::string sources =
        SourceFeed{{.shipped = std::filesystem::path{OPENSU_ASSETS_DIR} / sourcesFile, .kept = {}}}
            .shipped()
            .text;
    for (const std::string_view build : {"android-arm64-v8a", "android-x86_64"}) {
        const std::optional<EmulatorCatalog> android =
            EmulatorCatalog::parse(body, "/h", error, build, {}, sources);
        expect(android && android->find("mame2010-core") != nullptr &&
                   android->find("mame2010-core")->release.has_value(),
               "MAME 2010 comes from " OPENSU_DISPLAY_NAME "'s own build on Android");
    }
}

void coreBuildNamesTheRelease() {
    const std::string linux(64, 'a');
    const std::string android(64, 'b');
    const auto catalogOf = [&](const std::string& tag) {
        std::string error;
        std::optional<EmulatorCatalog> parsed = EmulatorCatalog::parse(
            R"({"emulators":[{"id":"mgba-core","name":"M","systems":["gba"],
                "core":"mgba_libretro","release":{"api":"https://h/api/releases/tags/)" +
                tag +
                R"(","downloads":"https://h/dl/",
                "assets":{"linux-x86_64":"^l\\.zip$","android-x86_64":"^a\\.zip$"},
                "library":{"linux-x86_64":")" +
                linux + R"(","android-x86_64":")" + android + R"("}}}]})",
            "/h", error, "linux-x86_64");
        return need(parsed, "the catalog with library pins parses");
    };
    const EmulatorCatalog first = catalogOf("2026-11-10");
    const EmulatorEntry* here = first.find("mgba-core");
    expect(here->release.value_or(ReleaseSource{}).library == linux,
           "this build checks its own library on extract");
    expect(coreBuildOf(here, linux) == "release:mgba-core@2026-11-10" &&
               coreBuildOf(here, android) == coreBuildOf(here, linux),
           "two builds' libraries of one tag are one core build");
    const EmulatorCatalog second = catalogOf("2026-12-01");
    expect(coreBuildOf(second.find("mgba-core"), android) != coreBuildOf(here, linux),
           "another tag is another build");
    const std::string changed(64, 'c');
    expect(coreBuildOf(here, changed) == "sha256:" + changed,
           "a library that is not a pinned one is named by its SHA-256");
    expect(coreBuildOf(nullptr, changed) == "sha256:" + changed,
           "a core the catalog does not have is named by its SHA-256");
    std::string error;
    expect(!EmulatorCatalog::parse(
               R"({"emulators":[{"id":"a","name":"A","systems":["gba"],"core":"mgba_libretro",
                   "release":{"api":"https://h/api/latest","downloads":"https://h/dl/",
                   "assets":{"linux-x86_64":"x"},"library":{"linux-x86_64":")" +
                   linux + R"("}}}]})",
               "/h", error) &&
               error.find("tag") != std::string::npos,
           "library pins without a pinned tag are refused");
}

void romsetSources() {
    std::string error;
    const std::optional<EmulatorCatalog> parsed = EmulatorCatalog::parse(
        R"({"emulators":[{"id":"a","name":"A","systems":["arcade"],"core":"fbneo_libretro",
            "romsets":{"files":["https://example.org/a.dat"]}}]})",
        "/h", error);
    expect(parsed && parsed->find("a")->romsets.files.front() == "https://example.org/a.dat",
           "a core's romset listings parse");
    expect(!EmulatorCatalog::parse(
               R"({"emulators":[{"id":"a","name":"A","systems":["arcade"],"core":"fbneo_libretro",
                   "romsets":{"files":["http://example.org/a.dat"]}}]})",
               "/h", error) &&
               error.find("HTTPS") != std::string::npos,
           "a listing that is not fetched over HTTPS is refused");
    expect(!EmulatorCatalog::parse(
               R"({"emulators":[{"id":"a","name":"A","systems":["arcade"],"core":"fbneo_libretro",
                   "romsets":{}}]})",
               "/h", error) &&
               error.starts_with("a:"),
           "empty romsets are refused, naming the entry");
}

void coreEntries() {
    std::string error;
    const std::optional<EmulatorCatalog> parsed = EmulatorCatalog::parse(
        R"({"emulators":[{"id":"snes-core","name":"S","systems":["snes"],"core":"snes9x_libretro"}]})",
        "/h", error);
    expect(parsed && parsed->find("snes-core")->core == "snes9x_libretro",
           "a core entry parses without launchers");
    expect(!EmulatorCatalog::parse(
               R"({"emulators":[{"id":"bad","name":"B","systems":["gb"],"core":"../evil"}]})", "/h",
               error) &&
               error.starts_with("bad:") && error.find("core") != std::string::npos,
           "a core that is not a core's name is refused, naming the entry");
    expect(!EmulatorCatalog::parse(R"({"emulators":[{"id":"both","name":"B","systems":["gb"],
              "core":"mgba_libretro","launchers":[{}]}]})",
                                   "/h", error) &&
               error.starts_with("both:") && error.find("launchers") != std::string::npos,
           "a core entry with launchers is refused, naming the entry");
    expect(!EmulatorCatalog::parse(R"({"emulators":[{"id":"none","name":"N","systems":["gb"]}]})",
                                   "/h", error) &&
               error == "none: no launchers and no core",
           "an entry with neither is refused");
    const std::optional<EmulatorCatalog> discs = EmulatorCatalog::parse(
        R"({"emulators":[{"id":"md","name":"M","systems":["megadrive","segacd"],
            "core":"genesis_plus_gx_libretro","withoutBios":"skipped","needsBios":["segacd"]}]})",
        "/h", error);
    expect(discs && discs->find("md")->needsBios == std::vector<std::string>{"segacd"},
           "a core names the systems that need a BIOS file");
    expect(!EmulatorCatalog::parse(R"({"emulators":[{"id":"md","name":"M","systems":["megadrive"],
            "core":"genesis_plus_gx_libretro","needsBios":["segacd"]}]})",
                                   "/h", error) &&
               error.starts_with("md:"),
           "a system the core does not run is refused there");
}

void xdgConfigFolder() {
    const EmulatorCatalog plain = EmulatorCatalog::shipped(OPENSU_ASSETS_DIR, "/home/p");
    const EmulatorEntry* duck = plain.find("duckstation");
    if (duck == nullptr || !duck->saves) {
        throw std::runtime_error{"DuckStation is listed with its memory cards"};
    }
    const SaveStore& cards = *duck->saves;
    expect(duck->config == "/home/p/.local/share/duckstation" &&
               cards.folder == "/home/p/.local/share/duckstation/memcards",
           "without XDG_CONFIG_HOME DuckStation keeps its data under ~/.local/share");
    expect(duck->configOf(true) ==
                   "/home/p/.var/app/org.duckstation.DuckStation/config/duckstation" &&
               cards.flatpakFolder ==
                   "/home/p/.var/app/org.duckstation.DuckStation/config/duckstation/memcards",
           "its Flatpak, whose sandbox sets XDG_CONFIG_HOME, keeps it in the sandbox's config");
    const EmulatorCatalog set =
        EmulatorCatalog::shipped(OPENSU_ASSETS_DIR, "/home/p", "/home/p/.config");
    const EmulatorEntry* duckSet = set.find("duckstation");
    if (duckSet == nullptr || !duckSet->saves) {
        throw std::runtime_error{"DuckStation is listed with its memory cards"};
    }
    const SaveStore& setCards = *duckSet->saves;
    expect(duckSet->config == "/home/p/.config/duckstation" &&
               setCards.folder == "/home/p/.config/duckstation/memcards",
           "with XDG_CONFIG_HOME set DuckStation keeps it there, as the game started reads it");
    const EmulatorEntry* pcsx2 = set.find("pcsx2");
    expect(pcsx2 != nullptr && pcsx2->config == "/home/p/.config/PCSX2",
           "an emulator without the rule keeps its catalog folder");
}

void malformedIsRefused() {
    std::string error;
    expect(!EmulatorCatalog::parse("[]", "/h", error), "not an object");
    expect(!EmulatorCatalog::parse(R"({"emulators":[{"name":"X","systems":["gb"],
              "launchers":[{"args":[]}]}]})",
                                   "/h", error) &&
               error.find("\"id\"") != std::string::npos,
           "a missing id is named");
    expect(!EmulatorCatalog::parse(R"({"emulators":[{"id":"x","name":"X","systems":["gb"],
              "launchers":[{}],"release":{"api":"a","asset":"(","downloads":"https://h/"}}]})",
                                   "/h", error) &&
               error.find("regular expression") != std::string::npos,
           "a bad asset pattern is named");
    expect(!EmulatorCatalog::parse(R"({"emulators":[{"id":"x","name":"X","systems":["gb"],
              "launchers":[{}],"release":{"api":"a","asset":"x","member":"[",
              "downloads":"https://h/"}}]})",
                                   "/h", error) &&
               error.find("\"member\" is not a regular expression") != std::string::npos,
           "a bad member pattern is named");
    expect(!EmulatorCatalog::parse(R"({"emulators":[{"id":"x","name":"X","systems":["gb"],
              "launchers":[{}],"release":{"api":"a","asset":"x","downloads":"https://h"}}]})",
                                   "/h", error) &&
               error.find("downloads") != std::string::npos,
           "a download host without its path is refused");
    expect(!EmulatorCatalog::parse(R"({"emulators":[
              {"id":"x","name":"X","systems":["gb"],"launchers":[{}]},
              {"id":"x","name":"Y","systems":["gb"],"launchers":[{}]}]})",
                                   "/h", error) &&
               error.find("twice") != std::string::npos,
           "an id listed twice is refused");
}

/// A package without the runner, as Google Play's: no core, and nothing openSU would download.
void withoutARunnerNothingDownloads() {
    config::Config config;
    config.home = "/home/p";
    config.dataDir = "/home/p/data";
    config.assetsDir = OPENSU_ASSETS_DIR;
    const EmulatorSetup bare = EmulatorSetup::standard(config, true, true);
    expect(!bare.catalog.entries().empty() && !bare.catalog.playsCores(),
           "only the standalone emulators are known");
    expect(!bare.catalog.downloadsAny(), "none of them can be downloaded");
    expect(bare.catalog.find("pcsx2") != nullptr, "an emulator the player installs still counts");
    expect(bare.shaders.root().parent_path().empty() && bare.presets.art().empty(),
           "no shader pack and no preset art is offered");

    config.retroRunner = "/usr/bin/opensu-retro";
    const EmulatorSetup whole = EmulatorSetup::standard(config, true, true);
    expect(whole.catalog.playsCores() && whole.catalog.downloadsAny(),
           "with the runner the cores are back");
}

} // namespace

int main() try {
    shippedCatalogParses();
    withoutARunnerNothingDownloads();
    xdgConfigFolder();
    coreReleasePerBuild();
    coreBuildNamesTheRelease();
    malformedIsRefused();
    coreEntries();
    romsetSources();
    std::puts("emulator_catalog: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
