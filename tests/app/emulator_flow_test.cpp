// Downloading an emulator from where the player meets its absence, through the shipping job,
// screens and ROM listing, against a fake release host: the details page's Download row with
// its progress, Play working once it is installed, and the Settings screen's Emulators category
// (update check, update, a refused update, Remove asked first, each system's default).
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
#include <system_error>
#include <thread>
#include <vector>

#include "details_controller.hpp"
#include "emulator_downloads.hpp"
#include "emulator_settings.hpp"
#include "layered_settings.hpp"
#include "library/emulator_choice.hpp"
#include "library/roms.hpp"
#include "look_parts.hpp"
#include "setting_sheet.hpp"
#include "support/fake_interface_text.hpp"
#include "support/release_server.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using gpu2d::ui::Action;
using test::expect;

constexpr auto wait = std::chrono::seconds{10};

struct Rig {
    explicit Rig(const fs::path& root)
        : root{withRom(root)},
          preferences{settings::Store{root / "settings.json"}, [](const std::string&) {
                      }} {
        server.publish("emu", "v1", 1, "Emu-1.AppImage", "build one");
        details.follow(library);
        details.follow(downloads.observed(), [this](const app::DetailsController::Shown& page) {
            return details.downloadOf(page.game);
        });
    }

    /// `root` with a Game Boy Advance ROM in its ROM folder.
    static fs::path withRom(const fs::path& root) {
        fs::create_directories(root / "ROM" / "gba");
        std::ofstream{root / "ROM" / "gba" / "Kirby.gba"} << "rom";
        return root;
    }

    library::roms::EmulatorSetup setup() const {
        library::roms::EmulatorSearch search;
        search.downloads = root / "emulators";
        return library::roms::EmulatorSetup{
            library::roms::EmulatorCatalog{{server.entry({.id = "emu",
                                                          .name = "Emu",
                                                          .system = "gba",
                                                          .asset = "^Emu-[0-9]+\\.AppImage$"})}},
            search,
            {}};
    }

    /// The game as the library lists it now.
    library::Game game() const {
        library::roms::Provider provider{{root / "ROM"}, setup(), library::roms::NameDb{}, {}, {}};
        std::vector<library::Game> games = provider.list(std::stop_token{});
        library::applyEmulatorPicks(gameSettings.layers(), games);
        return games.at(0);
    }

    /// The version of `id` that openSU downloaded, or empty.
    std::string versionInUse(std::string_view id) const {
        const std::optional<app::EmulatorDownloads::Build> record = downloads.downloaded(id);
        return record ? record->version : std::string{};
    }

    /// Hands the loop the job's news until a download ends.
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
    test::ReleaseServer server;
    app::Preferences preferences;
    app::GameSettings gameSettings{settings::GameSettingsStore{root / "game-settings.json"},
                                   root / "settings.json", [](const std::string&) {
                                   }};
    app::PortSession ports{root, root / "ports", [](const std::string&, bool) {
                           }};
    std::vector<std::pair<std::string, bool>> said;
    std::vector<std::string> launched;
    test::InterfaceRig face;
    gpu2d::ImageLoader loader;
    ui::IconAtlas icons{{}, loader};
    ui::ScreenImages images{loader, icons};
    const ui::Chrome chrome{.width = 1280.0f};
    int changes{0};
    /// Counts the library's reads after an emulator came or went.
    observe::Observable<int> library{0};
    audio::SdlSoundPlayer sounds;
    app::EmulatorDownloads downloads{
        setup(), app::EmulatorDownloads::Hooks{[this](const std::string& text, bool error) {
                                                   said.emplace_back(text, error);
                                               },
                                               [this] {
                                                   ++changes;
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
    app::GamePresentation presentation{gameSettings, nullptr, [] {
                                           return std::optional<fs::path>{};
                                       }};
    app::RetroSession retro{root / "run"};
    app::LayeredSettings layered{
        app::LayeredSettings::Sources{gameSettings,
                                      [this]() -> const library::roms::Emulators& {
                                          return emulators.found();
                                      },
                                      downloads.shaderPack(), downloads.presets(), presentation,
                                      retro, app::CoreOptionStore{root / "core-options"}},
        app::LayeredSettings::Hooks{[this](const std::string&) {
                                        return std::optional{game()};
                                    },
                                    []() -> const library::Game* {
                                        return nullptr;
                                    },
                                    [this] {
                                        ++changes;
                                    },
                                    [] {
                                    },
                                    [this](const std::string& text, bool error) {
                                        said.emplace_back(text, error);
                                    },
                                    [](const library::roms::PresetGaps&) {
                                    }}};
    app::LookParts lookParts{downloads, preferences, face.navigator, sounds,
                             [this](const std::string& text, bool error) {
                                 said.emplace_back(text, error);
                             }};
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
                launched.push_back(game.launch.program);
            },
            [](const library::Game&, app::RemoteSeat) {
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

/// The Emulators category's Downloads page, where each emulator's rows are.
ui::SettingsCategory downloadsOf(const app::EmulatorSettings& emulators) {
    return test::need(emulators.subPage("emulators.page.downloads"), "the Downloads page");
}

bool hasRow(const ui::SettingsCategory& page, const std::string& id) {
    for (const ui::SettingsRow& row : page.rows) {
        if (row.id == id) {
            return true;
        }
    }
    return false;
}

void detailsDownloadsTheMissingEmulator(const fs::path& root) {
    Rig rig{root};
    expect(rig.shown.launch.empty() && rig.shown.unavailable.find("Emu") != std::string::npos,
           "a ROM without its emulator cannot start");
    rig.details.open();
    rig.face.frame(1.0);
    const ui::SettingsRow* download = ui::actionOf(*rig.details.details(), ui::detailsDownloadId);
    expect(download != nullptr && download->label == "Download Emu" &&
               rig.details.details()->actions.front().id == ui::detailsDownloadId,
           "the details page offers the missing emulator right after Play");
    rig.press({Action::Down, Action::Accept});
    expect(rig.downloads.progress().has_value(), "A starts the download in the background");
    const auto until = std::chrono::steady_clock::now() + wait;
    while (!rig.downloads.downloaded("emu") && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    // Past the install, so the worker has ended before anything reports it.
    std::this_thread::sleep_for(std::chrono::milliseconds{100});
    expect(rig.downloads.progress().has_value(),
           "a finished download still runs until service() reports its end");
    rig.settle();
    expect(!rig.said.back().second && rig.said.back().first == "Emu v1 is installed" &&
               rig.changes == 1,
           "it is installed and the library is asked to read again");
    rig.details.service();
    rig.face.frame(1.0);
    expect(ui::actionOf(*rig.details.details(), ui::detailsDownloadId) == nullptr &&
               rig.face.navigator.focused() == ui::detailsLaunchId,
           "the Download row goes and focus is on Play");
    rig.press({Action::Accept});
    expect(rig.launched.size() == 1 && rig.launched[0].ends_with("Emu-1.AppImage"),
           "Play starts the game on the downloaded AppImage without leaving the page");
}

/// The Emulators category of a build without the runner: nothing in it leads to a download.
void withoutCoresNothingIsOffered(const fs::path& root) {
    Rig rig{root};
    library::roms::EmulatorSetup setup = rig.setup();
    setup.catalog = setup.catalog.installedByPlayerOnly();
    app::EmulatorDownloads downloads{std::move(setup),
                                     app::EmulatorDownloads::Hooks{[](const std::string&, bool) {
                                                                   },
                                                                   [] {
                                                                   },
                                                                   [] {
                                                                       return false;
                                                                   }}};
    const app::EmulatorSettings emulators{
        downloads, rig.preferences, app::EmulatorSettings::Hooks{[](const std::string&, bool) {
        }}};
    const ui::SettingsCategory page = emulators.page({});
    for (const char* id : {"emulators.check", "emulators.embedded", "emulators.page.bios",
                           "emulators.run.shader-presets", "emulators.run.overlay-art"}) {
        expect(!hasRow(page, id), "a row for cores or downloads is not shown");
    }
    expect(rowOf(downloadsOf(emulators), "emulators.run.emu").value == "Install it yourself",
           "an emulator is the player's to install");
    expect(!downloads.start("emu").empty() && !downloads.progress(), "and no download starts");
}

void detailsCancels(const fs::path& root) {
    Rig rig{root};
    rig.server.publish("emu", "v1", 1, "Emu-1.AppImage",
                       std::string(std::size_t{16} * 1024 * 1024, 'x'));
    rig.details.open();
    rig.face.frame(1.0);
    rig.press({Action::Down, Action::Accept, Action::Accept});
    rig.settle();
    expect(rig.said.back().first == "Emu download cancelled" && rig.changes == 0 &&
               !rig.downloads.downloaded("emu"),
           "A again cancels, and nothing is installed");
}

void settingsUpdateRemoveAndDefault(const fs::path& root) {
    Rig rig{root};
    expect(!rig.preferences.values().embeddedRunner, "games keep their own window by default");
    rig.emulators.run("emulators.embedded", 0);
    expect(rig.preferences.values().embeddedRunner, "the Embedded row turns it on");
    rig.emulators.run("emulators.embedded", 0);
    expect(!rig.preferences.values().embeddedRunner, "and off");
    ui::SettingsCategory page = downloadsOf(rig.emulators);
    expect(rowOf(page, "emulators.run.emu").value == "Download" &&
               rowOf(page, "emulators.run.emu").note.starts_with("Not installed"),
           "an emulator that is not here offers Download");
    expect(rowOf(page, "emulators.run.emu").secondary.empty(), "and nothing to remove");
    // What shows the downloads hears each change from here on.
    int told = 0;
    const observe::Subscription watch =
        rig.downloads.observed().subscribe([&told](const app::EmulatorDownloads::Standing&) {
            ++told;
        });
    rig.emulators.run("emulators.run.emu", 0);
    rig.settle();
    using Outcome = app::EmulatorDownloads::Finished::Outcome;
    const std::optional<app::EmulatorDownloads::Finished>& ended =
        rig.downloads.observed().get().finished;
    expect(told > 0 && ended && ended->id == "emu" && ended->outcome == Outcome::Installed &&
               rig.downloads.observed().get().downloading.empty(),
           "the end of a download is told");
    page = downloadsOf(rig.emulators);
    expect(rowOf(page, "emulators.run.emu")
                   .note.starts_with("AppImage (" OPENSU_DISPLAY_NAME ") v1") &&
               rowOf(page, "emulators.run.emu").secondary == "Remove",
           "once downloaded it shows its source and version, and can be removed");

    rig.server.publish("emu", "v2", 2, "Emu-2.AppImage", "build two");
    rig.emulators.run("emulators.check", 0);
    const auto until = std::chrono::steady_clock::now() + wait;
    while (!rig.downloads.check().done && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    // The loop takes the check's end and lists its updates.
    rig.downloads.service();
    page = downloadsOf(rig.emulators);
    expect(rowOf(page, "emulators.run.emu").value == "Update to v2" &&
               rowOf(rig.emulators.page(), "emulators.check").value == "See 1 update",
           "the check shows the available version and updates nothing");
    expect(rig.downloads.observed().get().updates.size() == 1, "the update found is told");
    expect(rig.versionInUse("emu") == "v1", "v1 is still in use");

    rig.server.publish("emu", "v2", 2, "Emu-2.AppImage", "build two", std::string(64, 'f'));
    rig.emulators.run("emulators.run.emu", 0);
    rig.settle();
    expect(rig.said.back().second && rig.said.back().first.find("SHA-256") != std::string::npos &&
               rig.versionInUse("emu") == "v1",
           "an update whose digest does not match is refused and v1 stays");

    rig.server.publish("emu", "v2", 2, "Emu-2.AppImage", "build two");
    rig.emulators.run("emulators.run.emu", 0);
    rig.settle();
    expect(rig.versionInUse("emu") == "v2" && !fs::exists(root / "emulators" / "emu" / "1"),
           "a verified update is switched to and the old version goes");

    expect(rowOf(downloadsOf(rig.emulators), "emulators.run.emu")
                   .secondaryConfirm.find("saves stay") != std::string::npos,
           "Remove asks first and says the saves stay");
    rig.emulators.remove("emulators.run.emu");
    expect(!rig.downloads.downloaded("emu") &&
               rowOf(downloadsOf(rig.emulators), "emulators.run.emu").secondary.empty(),
           "once confirmed, Remove removes it");
    expect(rig.downloads.observed().get().updates.empty(), "and told");

    const settings::Layer gba{settings::Layer::Kind::System, "gba"};
    rig.layered.set(rig.layered.forSystem("gba"), gba, std::string{library::emulatorKey}, "Emu");
    const settings::SettingLayers saved =
        settings::GameSettingsStore{root / "game-settings.json"}.load();
    const std::string* kept = saved.at(gba, library::emulatorKey);
    expect(rig.gameSettings.layers().at(gba, library::emulatorKey) != nullptr &&
               *rig.gameSettings.layers().at(gba, library::emulatorKey) == "Emu" &&
               kept != nullptr && *kept == "Emu",
           "a system's emulator is picked and kept");
    expect(rig.game().unavailable == "Emu is not installed", "the system's pick reaches its games");
    rig.layered.remove(gba, std::string{library::emulatorKey});
    expect(rig.gameSettings.layers().layers().empty(), "removing the pick goes back to Automatic");
}

/// The first check runs before the network is up: the next comes within seconds, not a day later.
void aFailedCheckIsTriedAgainSoon(const fs::path& root) {
    Rig rig{root};
    rig.emulators.run("emulators.run.emu", 0);
    rig.settle();
    const auto checkAt = [&rig](app::EmulatorDownloads::Clock::time_point now) {
        const auto until = std::chrono::steady_clock::now() + wait;
        rig.downloads.service(now);
        while (rig.downloads.check().running && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds{10});
        }
        rig.downloads.service(now);
    };
    const auto start = app::EmulatorDownloads::Clock::now();
    rig.server.put("/api/emu", "no release");
    rig.downloads.checkUpdates();
    checkAt(start);
    expect(!rig.downloads.check().failures.empty(), "the check fails");
    rig.server.publish("emu", "v2", 2, "Emu-2.AppImage", "build two");
    checkAt(start + std::chrono::seconds{5});
    expect(rig.downloads.updates().empty(), "a failed check is not repeated at once");
    checkAt(start + std::chrono::seconds{20});
    expect(rig.downloads.check().failures.empty() && rig.downloads.updates().size() == 1,
           "seconds later it is, and finds the update");
    rig.server.put("/api/emu", "no release");
    checkAt(start + std::chrono::hours{1});
    expect(rig.downloads.check().failures.empty(), "after a whole check the next waits its day");
}

/// The details page names the settings a game keeps of its own.
void aGamesChangedSettingsAreNamed(const fs::path& root) {
    Rig rig{root};
    const app::EditorContext game = rig.layered.forGame(rig.game());
    const settings::Schema schema = rig.layered.schemaOf(game);
    const settings::Setting* preset = schema.find("framegen.preset");
    expect(preset != nullptr, "the game offers frame generation");
    expect(rig.layered.changed(rig.game()).empty(), "nothing is changed yet");
    rig.layered.set(game, game.scopes.back(), preset->key, "adaptive-2");
    expect(rig.layered.changed(rig.game()) == std::vector<std::string>{"Frame generation"},
           "the changed setting is named by its label");
}

/// A game streamed from another device shows the touch controls, so it has the setting that turns
/// them off.
void aStreamedGameCanTurnTheTouchControlsOff(const fs::path& root) {
    const Rig rig{root};
    expect(rig.layered.schemaOf(rig.layered.forStreaming()).find("touch.show") != nullptr,
           "every streamed game has Touch controls");
}

/// On the sheet a game's settings open, the game's own value is added over the one for all games,
/// removed with X and put back, and the one for all games stays.
void aGamesSheetAddsAndRemovesAnOverride(const fs::path& root) {
    Rig rig{root};
    const app::EditorContext game = rig.layered.forGame(rig.game());
    const settings::Schema schema = rig.layered.schemaOf(game);
    const settings::Layer& own = game.scopes.back();
    const settings::Layer& all = game.scopes.front();
    const settings::Setting* setting = nullptr;
    for (const settings::ScopedValue& value : rig.layered.rows(schema, game, all)) {
        if (value.setting->type == settings::SettingType::Choice &&
            value.setting->choices.size() > 2) {
            setting = value.setting;
            break;
        }
    }
    if (setting == nullptr) {
        expect(false, "a setting with three values is offered to a ROM");
        return;
    }
    const std::string& everywhere = setting->choices[1].key;
    const std::string& mine = setting->choices[2].key;
    const auto keptAt = [&](const settings::Layer& level) {
        const std::string* value = rig.layered.layersOf().at(level, setting->key);
        return value == nullptr ? std::string{} : *value;
    };
    const auto on = [&](const char* what, Action action) {
        rig.face.frame(1.0);
        expect(rig.face.navigator.focus(what + std::to_string(static_cast<int>(own.kind))),
               "the sheet has the game's row");
        rig.press({action});
    };
    rig.layered.set(game, all, setting->key, everywhere);
    rig.face.navigator.push(
        std::make_unique<app::SettingSheet>(rig.layered, rig.face.navigator, rig.chrome, game,
                                            app::EditorLook::Page, setting->key, "Setting"));

    on("add/", Action::Accept);
    expect(keptAt(own) == everywhere, "an override starts at the value in effect");
    rig.layered.set(game, own, setting->key, mine);
    expect(keptAt(all) == everywhere, "the game's own changes alone");
    on("level/", Action::Secondary);
    expect(keptAt(own).empty() && keptAt(all) == everywhere, "X removes the override alone");
    on("add/", Action::Accept);
    expect(keptAt(own) == mine, "a removed override comes back with its value");
}

/// A launch asks once for what its look needs and starts either way; choosing a look asks again.
void aLooksPartsAreAskedForOnce(const fs::path& root) {
    Rig rig{root};
    constexpr library::roms::PresetGaps noShader{.shader = true};
    int started = 0;
    const auto start = [&started] {
        ++started;
    };
    expect(!rig.lookParts.before({}, start), "a whole look asks nothing");
    expect(rig.lookParts.before(noShader, start), "a launch waits for the answer");
    rig.lookParts.service();
    rig.face.frame(1.0);
    expect(rig.face.navigator.top() != nullptr && started == 0, "the question is up");
    expect(rig.lookParts.answerOpen(false), "it is answered");
    expect(rig.face.navigator.top() == nullptr && started == 1, "a no starts the game");
    expect(!rig.lookParts.before(noShader, start), "the next launch asks no more");
    expect(rig.lookParts.before({.shader = true, .frame = true}, start),
           "but for a part not asked about");
    rig.lookParts.service();
    rig.face.frame(1.0);
    expect(rig.lookParts.answerOpen(false), "it is answered");
    rig.lookParts.chosen(noShader);
    rig.lookParts.service();
    rig.face.frame(1.0);
    expect(rig.face.navigator.top() != nullptr, "choosing the look asks again");
}

} // namespace

int main() try {
    try {
        const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "emulator_flow";
        std::error_code ec;
        fs::remove_all(root, ec);
        detailsDownloadsTheMissingEmulator(root / "details");
        withoutCoresNothingIsOffered(root / "bare");
        detailsCancels(root / "cancel");
        settingsUpdateRemoveAndDefault(root / "settings");
        aFailedCheckIsTriedAgainSoon(root / "retry");
        aStreamedGameCanTurnTheTouchControlsOff(root / "streamed");
        aGamesChangedSettingsAreNamed(root / "changed");
        aGamesSheetAddsAndRemovesAnOverride(root / "sheet");
        aLooksPartsAreAskedForOnce(root / "look");
        fs::remove_all(root, ec);
        std::puts("emulator_flow: ok");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: unhandled exception: %s\n", error.what());
        return 1;
    }
} catch (...) {
    return opensu::test::escaped();
}
