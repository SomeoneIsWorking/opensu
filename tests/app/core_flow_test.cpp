// A built-in emulator's core downloaded from where the player meets its absence, through the
// shipping job, screens and ROM listing, against a fake buildbot: the details page's Download
// row, Play starting opensu-retro on the core, Settings › Runners › Emulators showing the buildbot
// as its source, the update check, an update and Remove, asked first, and a buildbot core moving
// to the release the catalog names once a check reads it.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "details_controller.hpp"
#include "emulator_downloads.hpp"
#include "emulator_settings.hpp"
#include "library/emulator_choice.hpp"
#include "library/roms.hpp"
#include "support/buildbot_server.hpp"
#include "support/fake_interface_text.hpp"
#include "support/release_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using gpu2d::ui::Action;
using test::expect;

constexpr auto wait = std::chrono::seconds{10};
constexpr std::string_view gbInfo =
    "firmware_count = 1\nfirmware0_path = \"gb_bios.bin\"\n"
    "firmware0_desc = \"Game Boy BIOS\"\nfirmware0_opt = \"true\"\n";

struct Rig {
    explicit Rig(const fs::path& root)
        : root{prepared(root)},
          preferences{settings::Store{root / "settings.json"}, [](const std::string&) {
                      }} {
        buildbot.publish("mgba_libretro", "2026-10-01", "core one", std::nullopt,
                         std::string{gbInfo});
        details.follow(library);
        details.follow(downloads.observed(), [this](const app::DetailsController::Shown& page) {
            return details.downloadOf(page.game);
        });
    }

    /// `root` with a Game Boy ROM and a opensu-retro to start.
    static fs::path prepared(const fs::path& root) {
        fs::create_directories(root / "ROM" / "gb");
        std::ofstream{root / "ROM" / "gb" / "Tetris.gb"} << "rom";
        fs::create_directories(root / "bin");
        std::ofstream{root / "bin" / "opensu-retro"} << "#!/bin/sh\n";
        fs::permissions(root / "bin" / "opensu-retro", fs::perms::owner_all);
        return root;
    }

    [[nodiscard]] library::roms::EmulatorSetup setup() const {
        library::roms::EmulatorEntry entry;
        entry.id = "gb-core";
        entry.name = "GB (libretro)";
        entry.systems = {"gb"};
        entry.core = "mgba_libretro";
        entry.withoutBios = library::roms::WithoutBios::Hle;
        library::roms::EmulatorSearch search;
        search.system = root / "bios";
        search.cores = library::roms::CoreSearch{root / "cores", {root / "system"}, {}};
        search.runner = root / "bin" / "opensu-retro";
        return library::roms::EmulatorSetup{
            library::roms::EmulatorCatalog{{entry}}, search, {}, buildbot.base()};
    }

    [[nodiscard]] library::Game game() const {
        library::roms::Provider provider{{root / "ROM"}, setup(), library::roms::NameDb{}, {}, {}};
        std::vector<library::Game> games = provider.list(std::stop_token{});
        library::applyEmulatorPicks(gameSettings.layers(), games);
        return games.at(0);
    }

    /// The core build openSU downloaded, or empty.
    [[nodiscard]] std::string version() const {
        return downloads.downloaded("gb-core").value_or(app::EmulatorDownloads::Build{}).version;
    }

    void settle() {
        const auto until = std::chrono::steady_clock::now() + wait;
        const std::size_t before = said.size();
        while (said.size() == before && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds{10});
            downloads.service();
        }
        expect(said.size() > before, "the download ends");
    }

    fs::path root;
    test::BuildbotServer buildbot;
    app::Preferences preferences;
    app::GameSettings gameSettings{settings::GameSettingsStore{root / "game-settings.json"},
                                   root / "settings.json", [](const std::string&) {
                                   }};
    app::PortSession ports{root, root / "ports", [](const std::string&, bool) {
                           }};
    std::vector<std::pair<std::string, bool>> said;
    std::vector<library::LaunchSpec> launched;
    test::InterfaceRig face;
    gpu2d::ImageLoader loader;
    ui::IconAtlas icons{{}, loader};
    ui::ScreenImages images{loader, icons};
    const ui::Chrome chrome{.width = 1280.0f};
    /// Counts the library's reads after an emulator came or went.
    observe::Observable<int> library{0};
    audio::SdlSoundPlayer sounds;
    app::EmulatorDownloads downloads{
        setup(), app::EmulatorDownloads::Hooks{[this](const std::string& text, bool error) {
                                                   said.emplace_back(text, error);
                                               },
                                               [this] {
                                                   emulators.rescan();
                                                   library.set(library.get() + 1);
                                               },
                                               [] {
                                                   return false;
                                               }}};
    app::EmulatorSettings emulators{
        downloads, preferences,
        app::EmulatorSettings::Hooks{[this](const std::string& text, bool error) {
                                         said.emplace_back(text, error);
                                     },
                                     [this] {
                                         ++updatesShown;
                                     }}};
    /// How often the updates were shown.
    int updatesShown{0};
    /// ROMs are never uninstalled; the details page here offers no Uninstall.
    app::UninstallPrompt uninstall{app::UninstallPrompt::Hooks{[](const library::Game&) {
                                                                   return app::Removal{};
                                                               },
                                                               [](const library::Game&) {
                                                                   return std::string{};
                                                               },
                                                               [](const std::string&, bool) {
                                                               }}};
    /// ROMs are never updated; the details page here offers no Update.
    app::UpdateRequest update{app::UpdateRequest::Hooks{[](const library::Game&) {
                                                            return std::string{};
                                                        },
                                                        [](const std::string&, bool) {
                                                        },
                                                        [](const library::Game&) {
                                                            return std::string{};
                                                        },
                                                        [](const library::Game&) {
                                                            return false;
                                                        },
                                                        [](const library::Game&) {
                                                        }}};
    library::Game shown = game();
    app::DetailsController details{
        app::DetailsController::Place{face.navigator, chrome, images}, sounds,
        app::DetailsController::Services{preferences, gameSettings, ports, downloads, uninstall,
                                         update},
        app::DetailsController::Hooks{
            [this] {
                return &shown;
            },
            [this](const std::string&) {
                shown = game();
                return std::optional{shown};
            },
            [this](const std::string&) {
                shown = game();
                return std::optional{shown};
            },
            [this](const library::Game& game) {
                launched.push_back(game.launch);
            },
            [](const library::Game&, app::RemoteSeat) {
            },
            [](const library::Game&) {
                return false;
            },
            [](const library::Game&) {
            },
            [](const library::Game&, bool) {
            },
            [](const library::Game&) {
                return false;
            },
            [](const library::Game&) {
                return false;
            },
            [](const library::Game&, bool) {
            },
            [this](const std::string& text, bool error) {
                said.emplace_back(text, error);
            },
            [](const library::Game&) {
            },
            [](const library::Game&, const std::function<std::vector<ui::SettingsCategory>()>&) {
            },
            [](const library::Game&) {
                return std::optional<std::vector<std::string>>{};
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
            },
            [](const std::string&) {
                return false;
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
                return std::string{};
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
                return app::SharedSaves::View{};
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
                return std::optional<retro::ResumeHeader>{};
            },
            [](const library::Game&) {
                return std::string{};
            },
            [] {
                return std::vector<ui::GameSettingsView::Partner>{};
            },
            [](const library::Game&, const std::string&) {
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
                return std::vector<library::Game>{};
            },
            [](const library::Game&) {
                return std::optional<std::string>{};
            },
            [](const library::Game&) {
                return std::string{};
            },
            [](const library::Game&) {
                return std::optional<std::string>{};
            },
            [](const library::Game&) {
                return std::optional<std::string>{};
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
                return std::optional<std::string>{};
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
                return std::optional<std::string>{};
            },
            [](const library::Game&) {
                return std::vector<ui::ElsewhereInstall>{};
            },
            [](const library::Game&, const std::string&) {
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
                return std::vector<std::string>{};
            },
            [](const library::Game&, const std::string&) {
            },
            [] {
            },
            [](const library::Game&) {
                return std::optional<std::string>{};
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
                return false;
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
                return false;
            },
            [](const library::Game&) {
            },
            [](const library::Game&) {
                return std::optional<std::string>{};
            },
            [](const library::Game&) {
            },
            [] {
            },
            [](const library::Game&) {
                return false;
            },
            [] {
            }}};

    /// Each action as a press, the stack settled after it.
    void press(std::initializer_list<Action> actions) {
        for (const Action action : actions) {
            face.navigator.act(action);
            details.service();
            face.frame(1.0);
        }
    }
};

const ui::SettingsRow& rowOf(const ui::SettingsCategory& page, const std::string& id) {
    for (const ui::SettingsRow& row : page.rows) {
        if (row.id == id) {
            return row;
        }
    }
    test::fail("a row with that id exists");
}

/// The Emulators category's page `id`: its Downloads or its BIOS files.
ui::SettingsCategory pageOf(const app::EmulatorSettings& emulators, std::string_view id) {
    return test::need(emulators.subPage(id), "the Emulators category's page");
}

ui::SettingsCategory downloadsOf(const app::EmulatorSettings& emulators) {
    return pageOf(emulators, "emulators.page.downloads");
}

ui::SettingsCategory biosOf(const app::EmulatorSettings& emulators) {
    return pageOf(emulators, "emulators.page.bios");
}

bool hasRow(const ui::SettingsCategory& page, const std::string& id) {
    for (const ui::SettingsRow& row : page.rows) {
        if (row.id == id) {
            return true;
        }
    }
    return false;
}

void waitForCheck(Rig& rig) {
    const auto until = std::chrono::steady_clock::now() + wait;
    while (!rig.downloads.check().done && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    // The loop takes the check's end and lists its updates.
    rig.downloads.service();
}

void detailsDownloadsTheCore(const fs::path& root) {
    Rig rig{root};
    expect(rig.shown.launch.empty() && rig.shown.emulatorOptions.size() == 1 &&
               rig.shown.emulatorOptions[0].downloadable,
           "a Game Boy ROM lists the built-in emulator, not yet downloaded");
    rig.details.open();
    rig.face.frame(1.0);
    const ui::SettingsRow* download = ui::actionOf(*rig.details.details(), ui::detailsDownloadId);
    expect(download != nullptr && download->label == "Download GB (libretro)",
           "the details page offers its core");
    rig.press({Action::Down, Action::Accept});
    rig.settle();
    expect(!rig.said.back().second &&
               rig.said.back().first == "GB (libretro) 2026-10-01 is installed",
           "the core is installed with its build date");
    rig.details.service();
    rig.face.frame(1.0);
    rig.press({Action::Accept});
    const fs::path core =
        root / "cores" / ("mgba_libretro" + std::string{library::roms::coreTarget.librarySuffix});
    expect(rig.launched.size() == 1 &&
               rig.launched[0].program == (root / "bin" / "opensu-retro").string() &&
               rig.launched[0].args ==
                   std::vector<std::string>{"--core", core.string(),
                                            (root / "ROM" / "gb" / "Tetris.gb").string()},
           "Play starts opensu-retro on the downloaded core");
}

void settingsUpdateAndRemove(const fs::path& root) {
    Rig rig{root};
    ui::SettingsCategory page = downloadsOf(rig.emulators);
    expect(rowOf(page, "emulators.run.gb-core").value == "Download",
           "Settings offers the core for download");
    rig.emulators.run("emulators.run.gb-core", 0);
    rig.settle();
    page = downloadsOf(rig.emulators);
    expect(rowOf(page, "emulators.run.gb-core").note.starts_with("libretro buildbot 2026-10-01") &&
               rowOf(page, "emulators.run.gb-core").secondary == "Remove",
           "once downloaded it names the buildbot and the build, and can be removed");

    rig.buildbot.publish("mgba_libretro", "2026-10-02", "core two");
    rig.emulators.run("emulators.check", 0);
    waitForCheck(rig);
    page = downloadsOf(rig.emulators);
    expect(rowOf(page, "emulators.run.gb-core").value == "Update to 2026-10-02" &&
               rowOf(rig.emulators.page(), "emulators.check").value == "See 1 update",
           "the check finds the newer build and updates nothing");
    expect(rowOf(rig.emulators.page(), "emulators.page.downloads").value ==
               "1 installed · 1 update",
           "the row leading to the cores says one of them has an update");
    rig.emulators.run("emulators.check", 0);
    expect(rig.updatesShown == 1 && !rig.downloads.check().running,
           "with an update waiting the row leads to it and checks nothing");
    expect(rig.version() == "2026-10-01", "the old build stays");

    rig.buildbot.publish("mgba_libretro", "2026-10-02", "core two", 0xdeadbeef);
    rig.emulators.run("emulators.run.gb-core", 0);
    rig.settle();
    expect(rig.said.back().second && rig.said.back().first.find("CRC-32") != std::string::npos &&
               rig.version() == "2026-10-01",
           "an update whose CRC-32 does not match is refused and the old build stays");

    rig.buildbot.publish("mgba_libretro", "2026-10-02", "core two");
    rig.emulators.run("emulators.run.gb-core", 0);
    rig.settle();
    expect(rig.version() == "2026-10-02" && !rig.downloads.updateAvailable("gb-core"),
           "the verified update is switched to");
    expect(rowOf(rig.emulators.page(), "emulators.check").value == "Everything is up to date" &&
               rowOf(rig.emulators.page(), "emulators.page.downloads").value == "1 installed" &&
               rowOf(downloadsOf(rig.emulators), "emulators.run.gb-core").value == "Up to date",
           "and is counted nowhere");
    rig.emulators.run("emulators.check", 0);
    waitForCheck(rig);
    expect(rig.updatesShown == 1 && rig.downloads.updates().empty(),
           "the row checks again then, and the same build is no update");

    expect(rowOf(downloadsOf(rig.emulators), "emulators.run.gb-core")
                   .secondaryConfirm.find("saves stay") != std::string::npos,
           "Remove asks first and says the saves stay");
    rig.emulators.remove("emulators.run.gb-core");
    expect(
        !rig.downloads.downloaded("gb-core") &&
            !fs::exists(root / "cores" /
                        ("mgba_libretro" + std::string{library::roms::coreTarget.librarySuffix})) &&
            rowOf(downloadsOf(rig.emulators), "emulators.run.gb-core").value == "Download",
        "once confirmed, Remove removes the core");
}

void systemCoreIsNotOurs(const fs::path& root) {
    Rig rig{root};
    fs::create_directories(root / "system");
    std::ofstream{root / "system" /
                  ("mgba_libretro" + std::string{library::roms::coreTarget.librarySuffix})}
        << "core";
    rig.emulators.rescan();
    const ui::SettingsCategory page = downloadsOf(rig.emulators);
    expect(rowOf(page, "emulators.run.gb-core").note.starts_with("Core · ") &&
               rowOf(page, "emulators.run.gb-core").value == "Installed" &&
               rowOf(page, "emulators.run.gb-core").secondary.empty(),
           "a core in a system folder reads as a core found here and offers no Remove");
    rig.emulators.run("emulators.check", 0);
    waitForCheck(rig);
    expect(rig.downloads.latest("gb-core").has_value() && rig.downloads.check().failures.empty(),
           "the check reads the buildbot's listing once for the cores");
    expect(rig.downloads.remove("gb-core") == OPENSU_DISPLAY_NAME " did not download it",
           "a core " OPENSU_DISPLAY_NAME " did not download is never removed");
}

void settingsShowTheBios(const fs::path& root) {
    Rig rig{root};
    expect(!hasRow(biosOf(rig.emulators), "emulators.bios.gb-core"),
           "a core not installed shows no BIOS");
    rig.emulators.run("emulators.run.gb-core", 0);
    rig.settle();
    ui::SettingsCategory page = biosOf(rig.emulators);
    expect(
        rowOf(page, "emulators.bios.gb-core").value == "HLE built in" &&
            rowOf(page, "emulators.bios.gb-core").label == "GB (libretro)" &&
            std::ranges::any_of(page.rows,
                                [](const ui::SettingsRow& row) {
                                    return row.kind == ui::RowKind::Heading &&
                                           row.label == "Game Boy";
                                }) &&
            rowOf(page, "emulators.bios.gb-core/gb_bios.bin").value == "Missing" &&
            rowOf(page, "emulators.bios.gb-core/gb_bios.bin").note == "Game Boy BIOS",
        "the downloaded core's info lists its BIOS under its console, missing, so it runs its HLE");
    fs::create_directories(root / "bios");
    std::ofstream{root / "bios" / "gb_bios.bin"} << "bios";
    page = biosOf(rig.emulators);
    expect(rowOf(page, "emulators.bios.gb-core").value == "Your BIOS file gb_bios.bin" &&
               rowOf(page, "emulators.bios.gb-core/gb_bios.bin").value == "In use",
           "a file in the system folder is the one in use");

    fs::remove(root / "cores" / "mgba_libretro.info");
    expect(rowOf(biosOf(rig.emulators), "emulators.bios.gb-core").value == "Not listed",
           "a core downloaded without its info says so");
    rig.emulators.run("emulators.check", 0);
    waitForCheck(rig);
    expect(rig.downloads.check().failures.empty() &&
               rowOf(biosOf(rig.emulators), "emulators.bios.gb-core/gb_bios.bin").value == "In use",
           "the update check fetches the missing info");
}

void buildbotCoreMovesToItsRelease(const fs::path& root) {
    Rig rig{root};
    rig.emulators.run("emulators.run.gb-core", 0);
    rig.settle();
    test::ReleaseServer server;
    const std::string file = "mgba_libretro" + std::string{library::roms::coreTarget.librarySuffix};
    server.publish("mgba", "2026-11-10", 7, "mgba_libretro-linux.zip",
                   test::zipfixture::buildZip({{file, "the fork's core", true, {}}}));
    library::roms::EmulatorSetup named = rig.setup();
    library::roms::EmulatorEntry entry = named.catalog.entries().front();
    entry.release = library::roms::ReleaseSource{
        server.base() + "/api/mgba", "^mgba_libretro-.+\\.zip$", server.base() + "/dl/"};
    entry.links = {"gb"};
    named.catalog = library::roms::EmulatorCatalog{{entry}};
    std::vector<std::string> told;
    bool playing = true;
    app::EmulatorDownloads downloads{
        named, app::EmulatorDownloads::Hooks{[&told](const std::string& text, bool error) {
                                                 told.push_back(error ? "error: " + text : text);
                                             },
                                             [] {
                                             },
                                             [&playing] {
                                                 return playing;
                                             }}};
    const auto serviceUntil = [&downloads](const std::function<bool()>& done) {
        const auto until = std::chrono::steady_clock::now() + wait;
        while (!done() && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds{10});
            downloads.service();
        }
        downloads.service();
    };
    const auto check = [&] {
        downloads.checkUpdates();
        serviceUntil([&downloads] {
            return downloads.check().done && !downloads.check().running;
        });
    };
    const fs::path rom = root / "ROM" / "gb" / "Tetris.gb";

    check();
    expect(told.empty() && downloads.updateAvailable("gb-core") &&
               downloads.discover().installed("gb-core")->source ==
                   library::roms::InstallSource::DownloadedCore,
           "no core is replaced while a game plays; the release is an ordinary update meanwhile");
    playing = false;
    serviceUntil([&told] {
        return !told.empty();
    });
    const library::roms::Emulators found = downloads.discover();
    expect(told == std::vector<std::string>{"GB (libretro) moved to " OPENSU_DISPLAY_NAME
                                            "'s build, which plays "
                                            "linked"} &&
               found.installed("gb-core")->source == library::roms::InstallSource::ReleasedCore &&
               found.installed("gb-core")->version == "2026-11-10" &&
               found.options("gb", rom).front().links && !downloads.updateAvailable("gb-core"),
           "once the game ends the buildbot core is replaced by the release's, which links");
    check();
    expect(told.size() == 1, "a core from the release is not moved again");
}

} // namespace

int main() try {
    try {
        const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "core_flow"};
        detailsDownloadsTheCore(scratch.path() / "details");
        settingsUpdateAndRemove(scratch.path() / "settings");
        systemCoreIsNotOurs(scratch.path() / "system");
        settingsShowTheBios(scratch.path() / "bios");
        buildbotCoreMovesToItsRelease(scratch.path() / "moved");
        std::puts("core_flow: ok");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: unhandled exception: %s\n", error.what());
        return 1;
    }
} catch (...) {
    return opensu::test::escaped();
}
