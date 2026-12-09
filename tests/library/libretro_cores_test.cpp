// Built-in emulators' libretro cores through the shipping code, against a fake buildbot: the
// listing read, the lookup order, a download checked against the listed CRC-32, a mismatch and an
// off-host redirect refused with nothing kept, removal, and a found core as a ROM's emulator.
#include <algorithm>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "library/core_target.hpp"
#include "library/emulators.hpp"
#include "library/libretro_cores.hpp"
#include "lucent/content.h"
#include "support/buildbot_server.hpp"
#include "support/release_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu::library::roms;
using opensu::library::EmulatorOption;
using opensu::library::LaunchSpec;
using opensu::test::expect;
using opensu::test::need;

/// `core`'s library file on this OS: `mgba_libretro.so`, `.dll` or `.dylib`.
std::string sha256Of(std::string_view bytes) {
    return lucent::content::sha256_hex(lucent::content::sha256(std::as_bytes(std::span{bytes})));
}

std::string lib(const std::string& core) {
    return core + std::string{coreTarget.librarySuffix};
}

constexpr auto anyProgress = [](std::uint64_t, std::uint64_t) {
    return true;
};

std::string read(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

void put(const fs::path& file, const std::string& bytes) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << bytes;
}

/// The files left in `dir`, by name, sorted.
std::vector<std::string> namesIn(const fs::path& dir) {
    std::vector<std::string> names;
    for (const fs::directory_entry& entry : fs::directory_iterator{dir}) {
        names.push_back(entry.path().filename().string());
    }
    std::ranges::sort(names);
    return names;
}

void listingIsRead() {
    const std::string index = "2026-09-01 0badf00d " + lib("2048_libretro") + ".zip\n" +
                              "2026-10-01\tA1B2C3D4 " + lib("mgba_libretro") + ".zip\r\n" +
                              "2026-10-01 nothex " + lib("snes9x_libretro") + ".zip\n";
    std::string error;
    const CoreBuild build =
        need(coreBuildIn(index, "mgba_libretro", "https://bb/n/", error), "a listed core is read");
    expect(build == CoreBuild{"mgba_libretro", "2026-10-01", 0xa1b2c3d4,
                              "https://bb/n/" + lib("mgba_libretro") + ".zip"},
           "with its date, CRC-32 and zip URL");
    expect(!coreBuildIn(index, "mesen_libretro", "https://bb/n/", error) &&
               error.find("does not list") != std::string::npos,
           "a core not listed says so");
    expect(!coreBuildIn(index, "snes9x_libretro", "https://bb/n/", error) &&
               error.find("CRC-32") != std::string::npos,
           "a malformed line is refused");
}

void lookupOrder(const fs::path& root) {
    const CoreSearch search{root / "ours", {root / "retroarch", root / "system"}, {}};
    expect(!search.find("mgba_libretro"), "no core anywhere is not found");
    put(root / "system" / lib("mgba_libretro"), "system");
    expect(need(search.find("mgba_libretro"), "found").file ==
               root / "system" / lib("mgba_libretro"),
           "the system folder's core is found");
    put(root / "retroarch" / lib("mgba_libretro"), "retroarch");
    expect(need(search.find("mgba_libretro"), "found").file ==
               root / "retroarch" / lib("mgba_libretro"),
           "RetroArch's folder comes before the system's");
    put(root / "ours" / lib("mgba_libretro"), "stray");
    expect(!need(search.find("mgba_libretro"), "found").downloaded,
           "a core in " OPENSU_DISPLAY_NAME "'s folder without a record is not " OPENSU_DISPLAY_NAME
           "'s download");
    const DownloadedCores store{root / "ours"};
    std::string error;
    expect(store.install({"mgba_libretro", "2026-10-01", 7, "u"}, "ours", "", error),
           "a record is written");
    const FoundCore ours = need(search.find("mgba_libretro"), "found");
    expect(ours.file == root / "ours" / lib("mgba_libretro") && ours.downloaded &&
               ours.downloaded->date == "2026-10-01" && read(ours.file) == "ours",
           OPENSU_DISPLAY_NAME "'s download comes first, with its record");
    const CoreSearch infos{root / "mine", {}, {root / "info"}};
    put(root / "info" / "mgba_libretro.info", "theirs");
    fs::create_directories(root / "mine");
    expect(infos.info("mgba_libretro") == "theirs", "a core installed another way has its info");
    expect(DownloadedCores{root / "mine"}.installInfo("mgba_libretro", "mine", error) &&
               infos.info("mgba_libretro") == "mine",
           OPENSU_DISPLAY_NAME "'s info comes first");
    expect(!infos.info("snes9x_libretro"), "a core without info has none");
}

/// Linux's standard search (`core_search_linux.cpp`); other OSes look in openSU's folder
/// alone.
void linuxStandardSearch() {
    const CoreSearch standard = CoreSearch::standard("/home/p", "/data/opensu");
    expect(standard.downloads == "/data/opensu/cores" &&
               standard.folders == std::vector<fs::path>{"/home/p/.config/retroarch/cores",
                                                         "/usr/lib64/libretro", "/usr/lib/libretro",
                                                         "/usr/lib/x86_64-linux-gnu/libretro"},
           "the standard search is " OPENSU_DISPLAY_NAME
           "'s downloads, RetroArch's, then the system's "
           "folders");
    expect(standard.infoFolders ==
               std::vector<fs::path>{"/home/p/.config/retroarch/info", "/usr/share/libretro/info"},
           "info files are looked for in RetroArch's and the system's info folders");
}

void downloadChecksAndSwitches(const fs::path& root) {
    opensu::test::BuildbotServer buildbot;
    const opensu::net::WebClient web;
    const CoreDownload download{web, buildbot.base()};
    const DownloadedCores store{root / "cores"};
    std::string error;

    const std::string info = "firmware_count = 1\nfirmware0_path = \"gba_bios.bin\"\n";
    buildbot.publish("mgba_libretro", "2026-10-01", "core one", std::nullopt, info);
    const CoreBuild first =
        need(download.latest(std::stop_token{}, "mgba_libretro"), "the listing is read");
    const DownloadedCore installed =
        need(download.install(std::stop_token{}, first, store, anyProgress),
             "a matching CRC-32 installs");
    expect(read(installed.file) == "core one" && installed.date == "2026-10-01" &&
               installed.crc32 == first.crc32 && installed.file == store.file("mgba_libretro"),
           "the core is taken out of the zip and recorded");
    std::vector<std::string> kept{"mgba_libretro.info", "mgba_libretro.json", lib("mgba_libretro")};
    std::ranges::sort(kept);
    expect(namesIn(store.root()) == kept, "only the core, its info and its record stay");
    expect(read(store.info("mgba_libretro")) == info, "the core's info is the buildbot's");

    buildbot.publish("mgba_libretro", "2026-10-02", "tampered", 0x12345678);
    const CoreBuild bad =
        need(download.latest(std::stop_token{}, "mgba_libretro"), "the update is read");
    expect(bad.date == "2026-10-02" && bad.crc32 != installed.crc32,
           "a newer build is told apart by its CRC-32");
    expect(download.install(std::stop_token{}, bad, store, anyProgress).error().find("CRC-32") !=
               std::string::npos,
           "a CRC-32 mismatch is refused and named");
    expect(store.find("mgba_libretro") == installed && read(installed.file) == "core one" &&
               namesIn(store.root()).size() == 3,
           "the core before stays and nothing of the download is kept");

    buildbot.publish("mgba_libretro", "2026-10-03", "core two");
    buildbot.redirect("/nightly/" + lib("mgba_libretro") + ".zip",
                      buildbot.otherHost() + lib("mgba_libretro") + ".zip");
    const CoreBuild moved = need(download.latest(std::stop_token{}, "mgba_libretro"), "read");
    expect(download.install(std::stop_token{}, moved, store, anyProgress)
                   .error()
                   .find("not on the buildbot") != std::string::npos,
           "a redirect off the buildbot's host is refused");
    expect(store.find("mgba_libretro") == installed && namesIn(store.root()).size() == 3,
           "and nothing of it is kept");

    buildbot.redirect("/nightly/" + lib("mgba_libretro") + ".zip",
                      buildbot.base() + lib("mgba_libretro") + ".zip");
    const DownloadedCore updated =
        need(download.install(std::stop_token{}, moved, store, anyProgress),
             "a redirect on the host is followed");
    expect(read(updated.file) == "core two" && store.find("mgba_libretro") == updated &&
               updated.date == "2026-10-03" && namesIn(store.root()).size() == 3,
           "and the verified update replaces the core");

    const CoreDownload offHost{web, buildbot.otherHost()};
    expect(offHost.install(std::stop_token{}, first, store, anyProgress)
                   .error()
                   .find("not on the buildbot") != std::string::npos,
           "a listing's URL off the folder's host is refused");

    expect(store.remove("mgba_libretro", error) && !store.find("mgba_libretro") &&
               namesIn(store.root()).empty(),
           "remove deletes the core, its info and its record");
}

void releasedCoreIsChecked(const fs::path& root) {
    opensu::test::BuildbotServer buildbot;
    opensu::test::ReleaseServer server;
    const opensu::net::WebClient web;
    const CoreDownload download{web, buildbot.base()};
    const EmulatorRelease release{web, {}};
    const DownloadedCores store{root / "cores"};
    const std::string core = "mame2010_libretro";
    const std::string info = "firmware_count = \"0\"\n";
    buildbot.publish(core, "2026-10-01", "the buildbot's", std::nullopt, info);
    const ReleaseSource source{server.base() + "/api/mame2010", "^mame2010_libretro-.+\\.zip$",
                               server.base() + "/dl/"};
    const auto zipped = [&core](const std::string& library) {
        return opensu::test::zipfixture::buildZip({{lib(core), library, true, {}}});
    };

    server.publish("mame2010", "2026-11-07", 1, "mame2010_libretro-x.zip", zipped("ours"));
    const ReleaseAsset asset = need(release.latest(std::stop_token{}, source), "read");
    const DownloadedCore installed =
        need(download.installRelease(std::stop_token{}, core, asset, sha256Of("ours"), release,
                                     store, anyProgress),
             "a released core whose digests match installs");
    expect(read(installed.file) == "ours" && installed.date == "2026-11-07" &&
               installed.url == asset.url && read(store.info(core)) == info,
           "it is the release's core, dated by its tag, with the buildbot's info");

    server.publish("mame2010", "2026-11-08", 4, "mame2010_libretro-x.zip", zipped("rebuilt"));
    const ReleaseAsset rebuilt = need(release.latest(std::stop_token{}, source), "read");
    expect(download.installRelease(std::stop_token{}, core, rebuilt, sha256Of("ours"), release,
                                   store, anyProgress)
                   .error()
                   .find("not the catalog's") != std::string::npos,
           "a library that is not the one the catalog pins is refused");
    server.publish("mame2010", "2026-11-08", 2, "mame2010_libretro-x.zip", zipped("tampered"),
                   std::string(64, '0'));
    const ReleaseAsset bad = need(release.latest(std::stop_token{}, source), "read");
    expect(download.installRelease(std::stop_token{}, core, bad, {}, release, store, anyProgress)
                   .error()
                   .find("SHA-256") != std::string::npos,
           "a digest mismatch is refused");
    server.publish("mame2010", "2026-11-09", 3, "mame2010_libretro-x.zip", zipped("unsigned"), "");
    const ReleaseAsset plain = need(release.latest(std::stop_token{}, source), "read");
    expect(download.installRelease(std::stop_token{}, core, plain, {}, release, store, anyProgress)
                   .error()
                   .find("no SHA-256") != std::string::npos,
           "a release without a digest is refused");
    expect(store.find(core) == installed && namesIn(store.root()).size() == 3,
           "the core before stays and nothing of either download is kept");
}

void cancelKeepsNothing(const fs::path& root) {
    opensu::test::BuildbotServer buildbot;
    const opensu::net::WebClient web;
    const CoreDownload download{web, buildbot.base()};
    const DownloadedCores store{root / "cores"};
    buildbot.publish("mesen_libretro", "2026-10-01", std::string(std::size_t{512} * 1024, 'x'));
    const CoreBuild build = need(download.latest(std::stop_token{}, "mesen_libretro"), "read");
    expect(download
               .install(std::stop_token{}, build, store,
                        [](std::uint64_t, std::uint64_t) {
                            return false;
                        })
               .stopped(),
           "a cancelled download is stopped");
    expect(!store.find("mesen_libretro") && namesIn(store.root()).empty(),
           "and leaves nothing behind");
}

void foundCoreIsAnEmulator(const fs::path& root) {
    EmulatorEntry entry;
    entry.id = "gba-core";
    entry.name = "GBA (built-in)";
    entry.systems = {"gba"};
    entry.core = "mgba_libretro";
    const EmulatorCatalog catalog{{entry}};
    EmulatorSearch search;
    search.cores = CoreSearch{root / "cores", {root / "system"}, {}};
    search.runner = root / "bin" / "opensu-retro";
    const fs::path rom = root / "Kirby.gba";

    expect(Emulators::discover(catalog, search, {}).installed("gba-core") == nullptr,
           "without its core a built-in emulator is not installed");
    const std::vector<EmulatorOption> missing =
        Emulators::discover(catalog, search, {}).options("gba", rom);
    expect(missing.size() == 1 && missing[0].name == "GBA (built-in)" && !missing[0].installed &&
               missing[0].downloadable && missing[0].id == "gba-core",
           "a ROM lists it as downloadable");

    put(root / "system" / lib("mgba_libretro"), "core");
    const Emulators noRunner = Emulators::discover(catalog, search, {});
    expect(noRunner.installed("gba-core") != nullptr &&
               noRunner.installed("gba-core")->problem.find("opensu-retro") != std::string::npos &&
               !noRunner.launch("gba", rom),
           "a core without " OPENSU_DISPLAY_NAME "'s runner cannot start, and says why");

    put(search.runner, "#!/bin/sh\n");
    fs::permissions(search.runner, fs::perms::owner_all);
    const Emulators found = Emulators::discover(catalog, search, {});
    const EmulatorInstall& install = *found.installed("gba-core");
    const std::string core = (root / "system" / lib("mgba_libretro")).string();
    expect(install.source == InstallSource::Core && install.where == core &&
               install.problem.empty() && !downloadedByOpenSU(install.source),
           "a core in a system folder is installed, not " OPENSU_DISPLAY_NAME "'s to remove");
    const LaunchSpec spec = need(found.launch("gba", rom), "the system's games start on it");
    expect(spec.program == search.runner.string() &&
               spec.args == std::vector<std::string>{"--core", core, rom.string()},
           "as opensu-retro --core <core> <rom>; the shell names its saves at launch");
    const std::vector<EmulatorOption> options = found.options("gba", rom);
    expect(options.size() == 1 && options[0].installed && options[0].launch.program == spec.program,
           "and the ROM's emulator options show it installed");
    expect(found.chosenName("gba") == "GBA (built-in)", "it serves the system when alone");

    std::string error;
    expect(DownloadedCores{root / "cores"}.install({"mgba_libretro", "2026-10-05", 9, "u"}, "ours",
                                                   "", error),
           OPENSU_DISPLAY_NAME " downloads one");
    const Emulators downloaded = Emulators::discover(catalog, search, {});
    const EmulatorInstall& ours = *downloaded.installed("gba-core");
    expect(ours.source == InstallSource::DownloadedCore && ours.version == "2026-10-05" &&
               label(ours.source) == "libretro buildbot" && downloadedByOpenSU(ours.source),
           OPENSU_DISPLAY_NAME
           "'s download is used first, from the libretro buildbot, with its date");
}

void releasedCoreLinks(const fs::path& root) {
    EmulatorEntry entry;
    entry.id = "mgba-core";
    entry.name = "mGBA (built-in)";
    entry.systems = {"gb", "gba"};
    entry.core = "mgba_libretro";
    entry.release = ReleaseSource{"https://h/api", "^m\\.zip$", "https://h/dl/"};
    entry.links = {"gba"};
    const EmulatorCatalog catalog{{entry}};
    EmulatorSearch search;
    search.cores = CoreSearch{root / "cores", {}, {}};
    search.runner = root / "bin" / "opensu-retro";
    put(search.runner, "#!/bin/sh\n");
    fs::permissions(search.runner, fs::perms::owner_all);
    const fs::path rom = root / "Kirby.gba";
    const DownloadedCores store{root / "cores"};
    std::string error;

    expect(
        store.install({"mgba_libretro", "2026-10-05", 9, "https://buildbot/mgba_libretro.so.zip"},
                      "theirs", "", error),
        "a buildbot core " OPENSU_DISPLAY_NAME " downloaded before");
    const Emulators buildbot = Emulators::discover(catalog, search, {});
    expect(buildbot.installed("mgba-core")->source == InstallSource::DownloadedCore &&
               !buildbot.options("gba", rom).front().links,
           "a buildbot core stays the buildbot's and does not link");

    expect(store.install({"mgba_libretro", "2026-11-10", 0, "https://h/dl/2026-11-10/m.zip"},
                         "ours", "", error),
           "the release's core");
    const Emulators released = Emulators::discover(catalog, search, {});
    expect(released.installed("mgba-core")->source == InstallSource::ReleasedCore &&
               label(InstallSource::ReleasedCore) == OPENSU_DISPLAY_NAME " build",
           "the release's core is " OPENSU_DISPLAY_NAME "'s build");
    expect(released.options("gba", rom).front().links && !released.options("gb", rom).front().links,
           "it links the systems the catalog names, no other");
    expect(released.chosenName("gba") == "mGBA (built-in)", "and serves its systems unpicked");
}

} // namespace

int main(int argc, char** argv) try {
    try {
        if (argc > 1 && std::string_view{argv[1]} == "linux-standard-search") {
            linuxStandardSearch();
            std::puts("libretro_cores: linux standard search ok");
            return 0;
        }
        const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "libretro_cores"};
        listingIsRead();
        lookupOrder(scratch.path() / "lookup");
        downloadChecksAndSwitches(scratch.path() / "download");
        releasedCoreIsChecked(scratch.path() / "released");
        cancelKeepsNothing(scratch.path() / "cancel");
        foundCoreIsAnEmulator(scratch.path() / "emulator");
        releasedCoreLinks(scratch.path() / "links");
        std::puts("libretro_cores: ok");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: unhandled exception: %s\n", error.what());
        return 1;
    }
} catch (...) {
    return opensu::test::escaped();
}
