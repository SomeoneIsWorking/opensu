// The Downloads screen's controller through the shipping owners: a store install against a stub
// fumarole, an emulator download against a fake release host, and Steam's queue against a fake
// Steam's DevTools. Each button reaches the owner of its row; Updates is the same screen's other
// tab.
#include "downloads_controller.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "downloads_screen.hpp"
#include "peer_installs.hpp"
#include "support/fake_interface_text.hpp"
#include "support/fake_steam.hpp"
#include "support/release_server.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using app::DownloadRow;
using app::DownloadState;
using gpu2d::ui::Action;
using test::expect;
using Clock = std::chrono::steady_clock;

constexpr auto wait = std::chrono::seconds{20};

fs::path writeStub(const fs::path& path, const std::string& body) {
    fs::create_directories(path.parent_path());
    std::ofstream{path} << "#!/bin/sh\n" << body;
    fs::permissions(path, fs::perms::owner_all);
    return path;
}

/// The shipping owners, wired as the shell wires them, with fakes only at the edges.
struct Rig {
    explicit Rig(const fs::path& root)
        : root{root},
          fumarole{writeStub(root / "bin" / "fumarole", R"([ "$1" = uninstall ] && exit 0
echo '{"event":"progress","bytes_done":42,"bytes_total":100}'
exec sleep 60
)")} {
        server.publish("emu", "v1", 1, "Emu-1.AppImage",
                       std::string(std::size_t{32} * 1024 * 1024, 'x'));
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

    /// Runs the loop until `done`, failing with `what` when it never is.
    template <typename Done> void until(Done done, const char* what) {
        const Clock::time_point stop = Clock::now() + wait;
        while (!done() && Clock::now() < stop) {
            std::this_thread::sleep_for(std::chrono::milliseconds{5});
            emulators.service();
            controller.service();
        }
        expect(done(), what);
    }

    /// Runs the loop until the Steam call is answered.
    void answered() {
        until(
            [this] {
                return !controller.answering();
            },
            "Steam answers");
    }

    /// Focuses `key`'s button `label` on the screen, and presses A.
    void press(const std::string& key, const std::string& label) {
        ui.frame(1.0);
        for (const app::DownloadsEntry& entry : controller.entries()) {
            if (entry.key != key) {
                continue;
            }
            for (std::size_t action = 0; action < entry.actions.size(); ++action) {
                if (entry.actions[action] == label &&
                    ui.navigator.focus(app::downloadButtonId(key, action))) {
                    ui.navigator.act(Action::Accept);
                    ui.frame(1.0);
                    return;
                }
            }
        }
        test::fail("the row shows the button");
    }

    [[nodiscard]] DownloadState stateOf(const std::string& key) const {
        const DownloadRow* row = controller.board().find(key);
        if (row == nullptr) {
            test::fail("the row is listed");
        }
        return row->state;
    }

    fs::path root;
    fs::path fumarole;
    test::ReleaseServer server;
    test::FakeSteam fakeSteam{[](const std::string&) {
        return nlohmann::json{};
    }};
    steam::DevTools devTools{fakeSteam.port()};
    steam::DownloadControl steamControl{devTools};
    std::vector<steam::Download> queue;
    steam::Client steamClient{
        steam::Client::Options{.home = root / "home",
                               .executablePath = {},
                               .session = "downloads-test",
                               .steamRoots = {},
                               .containment = opensu::launch::chooseContainment()}};
    app::Installs installs{steamClient,
                           app::GogInstallJob::Options{.dataDir = root / "data"},
                           fumarole.string(),
                           [](library::Source) {
                               return std::optional<fs::path>{};
                           },
                           [](const library::Game&) {
                               return false;
                           },
                           [](const library::Game&) {
                               return false;
                           },
                           [](const library::Game&) {
                               return false;
                           }};
    std::vector<std::pair<std::string, bool>> said;
    app::EmulatorDownloads emulators{
        setup(), app::EmulatorDownloads::Hooks{[this](const std::string& text, bool error) {
                                                   said.emplace_back(text, error);
                                               },
                                               [] {
                                               },
                                               [] {
                                                   return false;
                                               }}};
    app::WineRunners runners{root / "data",
                             {},
                             "",
                             false,
                             app::WineRunners::Hooks{.say =
                                                         [](const std::string&, bool) {
                                                         },
                                                     .changed =
                                                         [] {
                                                         },
                                                     .wanted =
                                                         [] {
                                                             return false;
                                                         },
                                                     .keepCurrent =
                                                         [] {
                                                             return true;
                                                         },
                                                     .inUse =
                                                         [] {
                                                             return app::WineRunners::InUse{};
                                                         },
                                                     .gameRunning =
                                                         [] {
                                                             return false;
                                                         }}};
    library::roms::RomsetLists romsetLists{root / "cache"};
    test::InterfaceRig ui;
    const ui::Chrome chrome{.width = 1280.0f};
    audio::SdlSoundPlayer sounds;
    std::vector<app::UpdatesController::GameUpdate> gameUpdates;
    std::vector<app::UpdatesController::EmulatorUpdate> emulatorUpdates;
    std::vector<std::string> emulatorsAsked;
    std::string emulatorCheck{"Reads each emulator's latest release"};
    int emulatorChecks{0};
    std::vector<std::string> gamesAsked;
    /// Whether opening a download closes the pages first even with Downloads in front.
    bool closeFirst{false};
    int updateAlls{0};
    app::UpdatesController updates{
        ui.navigator,
        {},
        app::UpdatesController::Hooks{
            .say =
                [](const std::string& /*text*/, bool /*error*/) {
                },
            .games =
                [this] {
                    // As the shell has them: how far each update is
                    // comes from the board.
                    std::vector<app::UpdatesController::GameUpdate> out = gameUpdates;
                    for (auto& game : out) {
                        game.updating = controller.board().progress(game.id);
                    }
                    return out;
                },
            .updateGame =
                [this](const std::string& id) {
                    gamesAsked.push_back(id);
                },
            .updateGames =
                [this] {
                    ++updateAlls;
                },
            .emulators =
                [this] {
                    std::vector<app::UpdatesController::EmulatorUpdate> out = emulatorUpdates;
                    for (auto& update : out) {
                        update.updating =
                            controller.board().progress(app::emulatorDownloadKey(update.id));
                    }
                    return out;
                },
            .updateEmulator =
                [this](const std::string& id) {
                    emulatorsAsked.push_back(id);
                    return std::string{};
                },
            .emulatorCheck =
                [this] {
                    return emulatorCheck;
                },
            .checkEmulators =
                [this] {
                    ++emulatorChecks;
                },
            .openDownload =
                [this](const std::string& id, bool emulator) {
                    // The shell's openDownloads: from anywhere but the
                    // Downloads screen in front, every page closes
                    // first.
                    if (closeFirst || !controller.inFront()) {
                        controller.close();
                        ui.navigator.clear();
                    }
                    controller.open(emulator ? app::emulatorDownloadKey(id) : id);
                },
            .show =
                [this] {
                    controller.show(app::DownloadsPane::Updates);
                },
            .shown =
                [this] {
                    return controller.isOpen() && controller.pane() == app::DownloadsPane::Updates;
                }}};
    app::DownloadsController controller{
        ui.navigator,
        chrome,
        app::DownloadsController::Sources{
            .installs = installs,
            .emulators = emulators,
            .runners = runners,
            .romsetLists = romsetLists,
            .steam = steamControl,
            .steamReady =
                [this] {
                    return steamReady;
                },
            .steamQueue =
                [this] {
                    return queue;
                },
            .titles = [](library::Source store, const std::string& id) -> std::string {
                return store == library::Source::Steam && id == "480" ? "Spacewar" : "";
            },
            .copies =
                [this] {
                    return copies;
                },
            .cancelCopy =
                [this](const std::string& id) {
                    cancelledCopies.push_back(id);
                    std::erase_if(copies, [&id](const app::CopyLook& copy) {
                        return copy.id == id;
                    });
                },
            .elsewhere =
                [this] {
                    return elsewhere;
                },
            .cancelElsewhere =
                [this](const std::string& id) {
                    cancelledElsewhere.push_back(id);
                },
            .workshop =
                [this] {
                    return workshopItems;
                },
            .cancelWorkshop =
                [this] {
                    ++workshopStops;
                }},
        updates,
        sounds,
        app::DownloadsController::Hooks{.say =
                                            [this](const std::string& text, bool error) {
                                                said.emplace_back(text, error);
                                            },
                                        .romsetListsEnded =
                                            [this] {
                                                ++listsEnded;
                                            },
                                        .openGame =
                                            [this](library::Source store, const std::string& id) {
                                                opened.emplace_back(store, id);
                                            }}};
    bool steamReady{false};
    std::vector<app::CopyLook> copies;
    std::vector<std::string> cancelledCopies;
    std::vector<app::CopyLook> elsewhere;
    std::vector<std::string> cancelledElsewhere;
    std::vector<app::CopyLook> workshopItems;
    int workshopStops{0};
    std::vector<std::pair<library::Source, std::string>> opened;
    int listsEnded{0};
};

/// A Steam game fumarole installs.
library::Game storeGame() {
    library::Game game;
    game.source = library::Source::Steam;
    game.fromFumarole = true;
    game.builds.windows = true;
    game.sourceId = "Fortnite";
    game.title = "Fortnite";
    return game;
}

void cancelReachesEachOwner(const fs::path& root) {
    Rig rig{root};
    expect(rig.installs.start(storeGame()).empty(), "an install starts");
    rig.controller.open();
    rig.ui.frame(1.0);
    expect(rig.controller.isOpen(), "the screen opens");
    rig.until(
        [&rig] {
            const DownloadRow* row = rig.controller.board().find("steam:Fortnite");
            return row != nullptr && row->state == DownloadState::Downloading;
        },
        "the install shows as downloading once fumarole reports progress");
    expect(rig.controller.entries().size() == 1, "the install is on the page");
    const app::DownloadsEntry& first = rig.controller.entries()[0];
    expect(first.title == "Fortnite" && first.source == "Steam" && first.state == "Downloading" &&
               first.figures.starts_with("42%") &&
               first.actions == std::vector<std::string>{"Pause", "Cancel"},
           "its row shows its source, state, percent, Pause and Cancel");

    library::Game second = storeGame();
    second.id = "steam:Second";
    second.sourceId = "Second";
    second.title = "Second";
    expect(rig.installs.start(second).empty(), "a second install waits instead of being refused");
    rig.until(
        [&rig] {
            return rig.controller.entries().size() == 2;
        },
        "the waiting install is listed");
    const app::DownloadsEntry& queued = rig.controller.entries()[1];
    expect(queued.key == "steam:Second" && queued.state == "Queued" &&
               queued.actions == std::vector<std::string>{"Remove"},
           "it shows as Queued, after the running one, with Remove");
    expect(rig.controller.board().figure("steam:Second") == "Queued" &&
               rig.controller.board().figure("steam:Fortnite") == "42%",
           "each game's own button shows Queued or the percent");
    rig.press("steam:Second", "Remove");
    rig.until(
        [&rig] {
            return rig.controller.entries().size() == 1 && rig.installs.waiting().empty();
        },
        "Remove takes it off the queue and the page");

    rig.press("steam:Fortnite", "Cancel");
    rig.until(
        [&rig] {
            // The shell's panel flow takes the reports; the install is over once the last is.
            (void)rig.installs.take();
            return !rig.installs.running();
        },
        "the install ends");
    rig.until(
        [&rig] {
            return rig.stateOf("steam:Fortnite") == DownloadState::Cancelled;
        },
        "cancel on its row cancels the store install");

    expect(rig.emulators.start("emu").empty(), "an emulator download starts");
    rig.controller.service();
    expect(rig.stateOf("emulator:emu") == DownloadState::Downloading &&
               rig.stateOf("steam:Fortnite") == DownloadState::Cancelled,
           "it is listed above the cancelled install");
    rig.press("emulator:emu", "Cancel");
    rig.until(
        [&rig] {
            return rig.stateOf("emulator:emu") == DownloadState::Cancelled;
        },
        "cancel on the emulator row cancels the emulator download");
    const std::optional<app::Installs::Status> install = rig.installs.status();
    expect(install && install->job.phase == app::InstallJob::Phase::Cancelled &&
               !rig.emulators.downloaded("emu"),
           "nothing was installed");
    expect(rig.controller.entries().size() == 2 && rig.controller.entries()[0].ended &&
               rig.controller.entries()[0].actions.empty() &&
               rig.controller.entries()[0].state == "Cancelled",
           "ended downloads stay on the page without buttons");

    const std::vector<app::DownloadLine> lines = rig.controller.lines();
    expect(lines.size() == 2 && lines[0].key == "emulator:emu" && lines[0].source == "Emulator" &&
               lines[0].state == "cancelled" && lines[1].key == "steam:Fortnite" &&
               lines[1].percent == 42,
           "the control channel sees the same rows");
    // The ended rows leave Clear finished focused; Back goes to the tabs, then closes.
    rig.ui.navigator.act(Action::Back);
    rig.ui.frame(1.0);
    expect(rig.controller.isOpen(), "Back from the list goes to the tabs");
    rig.ui.navigator.act(Action::Back);
    rig.ui.frame(1.0);
    expect(!rig.controller.isOpen(), "Back closes the screen");
}

void cancelReachesACopy(const fs::path& root) {
    Rig rig{root};
    rig.copies = {app::CopyLook{.id = "copy:pc:steam:504230",
                                .title = "Celeste",
                                .from = "Fedora",
                                .state = DownloadState::Downloading,
                                .done = 100,
                                .total = 400}};
    rig.controller.open();
    rig.ui.frame(1.0);
    rig.controller.service();
    const app::DownloadsEntry& copy = rig.controller.entries().at(0);
    expect(copy.title == "Celeste" && copy.source == "From Fedora" && copy.state == "Downloading" &&
               copy.actions == std::vector<std::string>{"Cancel"},
           "a copy from a paired " OPENSU_DISPLAY_NAME
           " is on the page with its source and a cancel");
    rig.press("peer:copy:pc:steam:504230", "Cancel");
    rig.controller.service();
    expect(rig.cancelledCopies == std::vector<std::string>{"copy:pc:steam:504230"} &&
               rig.stateOf("peer:copy:pc:steam:504230") == DownloadState::Cancelled,
           "Cancel on the copy stops it at its owner");
}

void cancelReachesAPairedDevice(const fs::path& root) {
    Rig rig{root};
    rig.elsewhere = {app::CopyLook{.kind = app::DownloadKind::LanInstall,
                                   .id = "fedora:steam:1472560",
                                   .title = "I Am Fish",
                                   .from = "Fedora",
                                   .state = DownloadState::Downloading,
                                   .fraction = 0.42}};
    rig.controller.open();
    rig.ui.frame(1.0);
    rig.controller.service();
    const app::DownloadsEntry& entry = rig.controller.entries().at(0);
    expect(entry.title == "I Am Fish" && entry.source == "On Fedora" && entry.figures == "42%",
           "an install on a paired device is on the page with its device and percent");
    rig.press("on:fedora:steam:1472560", "Cancel");
    expect(rig.cancelledElsewhere == std::vector<std::string>{"fedora:steam:1472560"},
           "Cancel on it asks that device to stop");
}

void workshopItemsAreOnThePage(const fs::path& root) {
    Rig rig{root};
    rig.workshopItems = {app::CopyLook{.kind = app::DownloadKind::Workshop,
                                       .id = "521890",
                                       .title = "Hello Neighbor",
                                       .state = DownloadState::Downloading,
                                       .done = 1'000'000,
                                       .total = 4'000'000}};
    rig.controller.open();
    rig.ui.frame(1.0);
    const app::DownloadsEntry entry = rig.controller.entries().front();
    expect(entry.key == "workshop:521890" && entry.title == "Hello Neighbor" &&
               entry.source == "Workshop items" && entry.figures.starts_with("25%"),
           "a game's Workshop items are on the page with how far they are");
    rig.press("workshop:521890", "Cancel");
    expect(rig.workshopStops == 1, "Cancel on them stops them");
    rig.workshopItems.clear();
    rig.controller.service();
    expect(rig.controller.board().find("workshop:521890")->state == DownloadState::Cancelled,
           "and they read cancelled");
}

/// The host's side: what a paired device asks for is queued as this device's own Install queues it,
/// reported as Downloads shows it, called off from afar, and refused in this device's words.
void aPairedDeviceInstallsHere(const fs::path& root) {
    using lan::wire::InstallStage;
    Rig rig{root};
    lan::InstallDesk desk;
    const lan::Peer tablet{"tablet", "Tablet"};
    library::Game game = storeGame();
    game.id = "steam:Fortnite";
    library::Game second = storeGame();
    second.id = "steam:Second";
    second.sourceId = "Second";
    second.title = "Second";
    library::Game here = storeGame();
    here.id = "steam:Here";
    here.sourceId = "Here";
    here.title = "Here";
    here.installed = true;
    const std::vector<library::Game> games{game, second, here};
    app::PeerInstalls peers{
        rig.installs, rig.controller,
        app::PeerInstalls::Hooks{.desk =
                                     [&desk] {
                                         return &desk;
                                     },
                                 .game = [&games](const std::string& id) -> const library::Game* {
                                     const auto found =
                                         std::ranges::find(games, id, &library::Game::id);
                                     return found == games.end() ? nullptr : &*found;
                                 },
                                 .say =
                                     [&rig](const std::string& text, bool error) {
                                         rig.said.emplace_back(text, error);
                                     }}};
    const auto standing = [&desk, &tablet](const std::string& id) {
        for (const lan::wire::InstallStatus& status : desk.standing(tablet, {})) {
            if (status.game == id) {
                return status;
            }
        }
        test::fail("the asker hears of its install");
    };
    const auto becomes = [&](const std::string& id, InstallStage stage, const char* what) {
        rig.until(
            [&] {
                static_cast<void>(rig.installs.take());
                peers.service();
                return standing(id).stage == stage;
            },
            what);
    };
    const auto ask = [&](const std::string& id) {
        std::string refusal;
        expect(desk.ask(tablet, id, refusal), "the desk takes the ask");
        peers.service();
    };

    ask("steam:Fortnite");
    expect(rig.installs.underWay(game), "the install is this device's own");
    expect(rig.said ==
               std::vector<std::pair<std::string, bool>>{
                   {"Tablet is installing Fortnite here.", false}},
           "a player here is told who asked, and asked nothing");
    expect(rig.ui.navigator.screens().empty(), "no question opens here");
    becomes("steam:Fortnite", InstallStage::Downloading, "it is reported downloading");
    rig.until(
        [&] {
            peers.service();
            return standing("steam:Fortnite").percent == 42;
        },
        "with the percent Downloads shows");
    ask("steam:Second");
    becomes("steam:Second", InstallStage::Queued, "a second one waits its turn");
    expect(desk.cancel(tablet, "steam:Second"), "the asker calls the waiting one off");
    becomes("steam:Second", InstallStage::Cancelled, "it leaves the queue");
    expect(rig.installs.waiting().empty(), "and is not started");

    ask("steam:Here");
    expect(standing("steam:Here").stage == InstallStage::Failed &&
               standing("steam:Here").note == "Here is installed already.",
           "a game installed here already is refused with why");
    ask("steam:Gone");
    expect(standing("steam:Gone").stage == InstallStage::Failed &&
               !standing("steam:Gone").note.empty(),
           "and one no longer in the library");

    expect(desk.cancel(tablet, "steam:Fortnite"), "the asker calls the running one off");
    becomes("steam:Fortnite", InstallStage::Cancelled, "it stops");
    ask("steam:Fortnite");
    expect(standing("steam:Fortnite").stage != InstallStage::Cancelled,
           "asked for again, the end before is not taken for this one's");
    expect(desk.cancel(tablet, "steam:Fortnite"), "called off again");
    becomes("steam:Fortnite", InstallStage::Cancelled, "it stops again");
}

void updatesAreATab(const fs::path& root) {
    Rig rig{root};
    rig.gameUpdates = {{"g1", "Celeste", "Steam"}};
    rig.controller.open();
    rig.ui.frame(1.0);
    expect(rig.ui.navigator.focused() == "tabs/downloads" &&
               rig.ui.navigator.find("tabs/updates") != nullptr,
           "Downloads opens on its Downloads tab, beside Updates");
    rig.updates.open("games", "game.g1");
    rig.ui.frame(1.0);
    expect(rig.controller.isOpen() && rig.controller.pane() == app::DownloadsPane::Updates &&
               rig.updates.isOpen() && rig.updates.pending() == 1,
           "Updates opens as the same screen's Updates tab");
    expect(rig.ui.navigator.find("kinds/games") != nullptr &&
               rig.ui.navigator.focused() == "game.g1",
           "the tab holds the kinds of update and the game's row");
    rig.updates.run("games.all", 0);
    expect(rig.updateAlls == 1, "Update all on Games asks for every game's update");

    rig.emulatorUpdates = {{"emu", "Emu", "v1", "v2"}, {"core", "Core", "a", "b"}};
    rig.updates.open("emulators", "emulators.all");
    rig.ui.frame(1.0);
    expect(rig.ui.navigator.find("kinds/emulators") != nullptr &&
               rig.ui.navigator.focused() == "emulators.all" && rig.updates.pending() == 3,
           "emulator updates have their own tab beside the games, headed by Update all");
    rig.updates.run("emulators.all", 0);
    expect(rig.emulatorsAsked == std::vector<std::string>{"emu", "core"},
           "Update all queues every emulator update, in order");
    rig.updates.run("emulators.check", 0);
    rig.emulatorCheck = "Checking…";
    rig.updates.service();
    const std::vector<ui::SettingsRow>& listed =
        std::ranges::find(rig.updates.tabs(), "emulators", &ui::SettingsCategory::id)->rows;
    expect(rig.emulatorChecks == 1 && listed.size() == 4 && listed.back().note == "Checking…",
           "Check now under them looks again and follows how that goes");
    rig.controller.choose(app::DownloadsPane::Downloads);
    expect(!rig.updates.isOpen(), "the Downloads tab is not the Updates pane");
}

/// The button row `id` on the Updates tab `tab` reads.
std::string buttonOf(app::UpdatesController& updates, const std::string& tab,
                     const std::string& id) {
    for (const ui::SettingsCategory& category : updates.tabs()) {
        if (category.id != tab) {
            continue;
        }
        for (const ui::SettingsRow& row : category.rows) {
            if (row.id == id) {
                return row.value;
            }
        }
    }
    test::fail("the Updates tab lists the row");
}

/// Presses A on row `id` of the Updates pane, as the player does.
void pressRow(Rig& rig, const std::string& id) {
    rig.ui.frame(1.0);
    expect(rig.ui.navigator.focus(id), "the row is on the Updates tab");
    rig.ui.frame(1.0);
    rig.ui.navigator.act(Action::Accept);
    rig.ui.frame(1.0);
    rig.ui.frame(1.0);
}

void updateButtonFollowsItsDownload(const fs::path& root) {
    Rig rig{root};
    const std::string row = "game.steam:Fortnite";
    rig.gameUpdates = {{"steam:Fortnite", "Fortnite", "Steam"}};
    rig.updates.open("games", row);
    rig.ui.frame(1.0);
    rig.updates.service();
    expect(rig.updates.summed().get() == "See 1 update", "About's line follows the updates");
    expect(buttonOf(rig.updates, "games", row) == "Update",
           "a game with nothing under way reads Update");

    expect(rig.installs.start(storeGame()).empty(), "the game's job starts");
    rig.until(
        [&rig] {
            const DownloadRow* found = rig.controller.board().find("steam:Fortnite");
            return found != nullptr && found->state == DownloadState::Downloading;
        },
        "the job shows as downloading once fumarole reports progress");
    rig.updates.service();
    expect(buttonOf(rig.updates, "games", row) == "Updating (42%)",
           "while its job runs the game's button reads Updating with the percent");

    pressRow(rig, row);
    expect(rig.gamesAsked.empty(), "pressing it does not ask for the update again");
    expect(rig.controller.isOpen() && rig.controller.pane() == app::DownloadsPane::Downloads,
           "pressing it keeps the screen open on its Downloads tab");
    expect(rig.ui.navigator.focused() == app::downloadButtonId("steam:Fortnite", 0),
           "with the game's download focused");

    // Every page closed first, as from the details page: the screen is opened again, not left
    // closing.
    rig.closeFirst = true;
    rig.updates.open("games", row);
    pressRow(rig, row);
    expect(rig.controller.isOpen() && rig.controller.pane() == app::DownloadsPane::Downloads &&
               rig.ui.navigator.focused() == app::downloadButtonId("steam:Fortnite", 0),
           "closing the pages first still leaves Downloads open on the game's download");
    rig.closeFirst = false;

    rig.emulatorUpdates = {{"emu", "Emu", "v1", "v2"}};
    expect(rig.emulators.start("emu").empty(), "the emulator's download starts");
    rig.controller.service();
    rig.updates.open("emulators", "emulator.emu");
    rig.ui.frame(1.0);
    rig.updates.service();
    const std::string emulator = buttonOf(rig.updates, "emulators", "emulator.emu");
    expect(emulator == "Updating" || emulator.starts_with("Updating ("),
           "while its download runs the emulator's button reads Updating");
    rig.updates.run("emulators.all", 0);
    expect(rig.emulatorsAsked.empty(), "Update all leaves the one already downloading");
    pressRow(rig, "emulator.emu");
    expect(rig.emulatorsAsked.empty() && rig.controller.pane() == app::DownloadsPane::Downloads &&
               rig.ui.navigator.focused() == app::downloadButtonId("emulator:emu", 0),
           "pressing it opens the emulator's download instead of asking again");

    rig.press("emulator:emu", "Cancel");
    rig.press("steam:Fortnite", "Cancel");
    rig.until(
        [&rig] {
            (void)rig.installs.take();
            return !rig.installs.running() &&
                   rig.stateOf("emulator:emu") == DownloadState::Cancelled;
        },
        "both downloads end");
    rig.updates.service();
    expect(buttonOf(rig.updates, "games", row) == "Update",
           "once the job is over the button reads Update again");
}

void steamButtonsCallSteam(const fs::path& root) {
    Rig rig{root};
    rig.steamReady = true;
    rig.queue = {steam::Download{.appId = "480",
                                 .progress = 0.25,
                                 .active = true,
                                 .queueIndex = 0,
                                 .bytesDone = 1'000'000'000,
                                 .bytesTotal = 4'000'000'000,
                                 .bytesPerSecond = 12'300'000,
                                 .updateState = "Downloading"},
                 steam::Download{.appId = "70", .queueIndex = 1},
                 steam::Download{.appId = "71", .queueIndex = 2}};
    rig.controller.open();
    const std::vector<app::DownloadsEntry>& entries = rig.controller.entries();
    expect(entries.size() == 3 && entries[0].key == "steam:480" && entries[1].key == "steam:70" &&
               entries[2].key == "steam:71",
           "Steam's queue is listed in its order");
    expect(entries[0].title == "Spacewar" && entries[0].source == "Steam" &&
               entries[0].figures == "25%  ·  1.0 GB of 4.0 GB  ·  12.3 MB/s" &&
               entries[0].actions == std::vector<std::string>{"Pause", "Game page"},
           "the active download shows its bytes and rate and pauses");
    rig.controller.press("steam:480", 1);
    expect(
        rig.opened ==
            std::vector<std::pair<library::Source, std::string>>{{library::Source::Steam, "480"}},
        "Game page opens the page of the game the row downloads");
    expect(entries[1].actions == std::vector<std::string>{"Download now", "Move down", "Remove"},
           "the next in line can start now, move down or go");

    rig.press("steam:480", "Pause");
    rig.answered();
    expect(rig.fakeSteam.calls().back() == "SteamClient.Downloads.EnableAllDownloads(false, \"0\")",
           "Pause pauses Steam's queue");

    rig.press("steam:70", "Move down");
    rig.answered();
    expect(rig.fakeSteam.calls().back() == "SteamClient.Downloads.SetQueueIndex(70, 2, \"0\")",
           "Move down moves it one place down");

    rig.press("steam:71", "Download now");
    rig.answered();
    expect(rig.fakeSteam.calls().back() == "SteamClient.Downloads.ResumeAppUpdate(71, \"0\")",
           "Download now starts it ahead of the rest");

    rig.press("steam:71", "Remove");
    rig.answered();
    expect(rig.fakeSteam.calls().back() ==
               "SteamClient.Downloads.RemoveFromDownloadList(71, \"0\")",
           "Remove takes it off Steam's list");
    expect(rig.controller.board().find("steam:71") == nullptr &&
               rig.controller.entries().size() == 2,
           "and off the page while Steam still lists it");
    expect(rig.said.empty(), "nothing was refused");

    rig.queue = {steam::Download{.appId = "480", .paused = true, .queueIndex = 0},
                 steam::Download{.appId = "70", .queueIndex = 1}};
    rig.controller.service();
    expect(rig.controller.entries()[0].state == "Paused" &&
               rig.controller.entries()[0].actions ==
                   std::vector<std::string>{"Resume", "Remove", "Game page"},
           "the paused head resumes or goes");
    rig.press("steam:480", "Resume");
    rig.answered();
    expect(rig.fakeSteam.calls().back() == "SteamClient.Downloads.EnableAllDownloads(true, \"0\")",
           "Resume resumes Steam's queue");
}

void steamRefusalIsSaid(const fs::path& root) {
    Rig rig{root};
    std::uint16_t port = 0;
    {
        const test::FakeSteam gone{[](const std::string&) {
            return nlohmann::json{};
        }};
        port = gone.port();
    }
    steam::DevTools closed{port};
    steam::DownloadControl control{closed};
    app::DownloadsController controller{
        rig.ui.navigator,
        rig.chrome,
        app::DownloadsController::Sources{
            .installs = rig.installs,
            .emulators = rig.emulators,
            .runners = rig.runners,
            .romsetLists = rig.romsetLists,
            .steam = control,
            .steamReady =
                [] {
                    return true;
                },
            .steamQueue =
                [] {
                    return std::vector{
                        steam::Download{.appId = "480", .active = true, .queueIndex = 0}};
                },
            .titles =
                [](library::Source, const std::string&) {
                    return std::string{};
                },
            .copies =
                [] {
                    return std::vector<app::CopyLook>{};
                },
            .cancelCopy =
                [](const std::string&) {
                },
            .elsewhere =
                [] {
                    return std::vector<app::CopyLook>{};
                },
            .cancelElsewhere =
                [](const std::string&) {
                },
            .workshop =
                [] {
                    return std::vector<app::CopyLook>{};
                },
            .cancelWorkshop =
                [] {
                }},
        rig.updates,
        rig.sounds,
        app::DownloadsController::Hooks{
            .say =
                [&rig](const std::string& text, bool error) {
                    rig.said.emplace_back(text, error);
                },
            .romsetListsEnded =
                [] {
                },
            .openGame =
                [](library::Source /*store*/, const std::string& /*id*/) {
                }}};
    controller.open();
    rig.ui.frame(1.0);
    expect(rig.ui.navigator.focus(app::downloadButtonId("steam:480", 0)), "Pause is on the screen");
    rig.ui.navigator.act(Action::Accept);
    const Clock::time_point stop = Clock::now() + wait;
    while (controller.answering() && Clock::now() < stop) {
        std::this_thread::sleep_for(std::chrono::milliseconds{5});
        controller.service();
    }
    expect(rig.said.size() == 1 && rig.said[0].second &&
               rig.said[0].first.starts_with("Steam would not pause downloads"),
           "a call Steam does not take is told to the player");
    expect(controller.board().find("steam:480")->title == "Steam app 480",
           "a game the library does not know is named by its id");
}

void figures() {
    DownloadRow row{.key = "gog:1",
                    .store = library::Source::Gog,
                    .title = "Gwent",
                    .state = DownloadState::Downloading,
                    .fraction = 0.429,
                    .bytesDone = 900,
                    .bytesTotal = 2'500'000,
                    .secondsLeft = 3 * 3600 + 125};
    expect(app::entryOf(row).figures == "42%  ·  900 B of 2.5 MB  ·  3 h 2 min left",
           "percent, bytes and time left, in that order");
    expect(app::entryOf(row).state == "Downloading", "a first install downloads");
    row.update = true;
    expect(app::entryOf(row).state == "Updating", "an update that moves bytes reads Updating");
    row.update = false;
    row.state = DownloadState::Queued;
    row.fraction.reset();
    row.bytesTotal = 0;
    row.secondsLeft.reset();
    row.detail = "Waiting for the store";
    expect(app::entryOf(row).figures == "Waiting for the store",
           "an unmeasured install shows its owner's line");
    row.state = DownloadState::Failed;
    row.fraction = 0.5;
    row.detail = "Not enough disk space";
    const app::DownloadsEntry failed = app::entryOf(row);
    expect(failed.failed && failed.ended && failed.figures == "Not enough disk space" &&
               !failed.fraction && failed.actions.empty(),
           "a failed download says why, with no bar or buttons");
    row.kind = app::DownloadKind::Core;
    row.store.reset();
    expect(app::entryOf(row).source == "Core", "a core is its own source");

    const DownloadRow removing{.key = "gog:2",
                               .store = library::Source::Gog,
                               .title = "Gwent",
                               .state = DownloadState::Uninstalling,
                               .detail = "Removing its files"};
    const app::DownloadsEntry entry = app::entryOf(removing);
    expect(entry.state == "Uninstalling" && entry.figures == "Removing its files" && !entry.ended &&
               !entry.fraction && entry.actions.empty(),
           "an uninstall reads as uninstalling, with no bar and no buttons");
}

library::roms::EmulatorEntry arcadeCore(std::string id, std::string name, std::string url) {
    library::roms::EmulatorEntry entry;
    entry.id = std::move(id);
    entry.name = std::move(name);
    entry.systems = {"arcade"};
    entry.core = entry.id + "_libretro";
    entry.romsets = library::roms::RomsetSource{{std::move(url)}, std::nullopt};
    return entry;
}

void romsetListsAreRows(const fs::path& root) {
    Rig rig{root};
    const std::string listing =
        R"(<datafile><game name="a"><rom name="a.1" size="1" crc="12345678"/></game></datafile>)";
    rig.server.put("/lists/mame2010.xml", listing);
    const auto now = library::roms::RomsetLists::Clock::now();
    rig.romsetLists.want(
        arcadeCore("mame2010-core", "MAME 2010", rig.server.base() + "/lists/mame2010.xml"), now);
    rig.romsetLists.want(
        arcadeCore("fbneo-core", "FinalBurn Neo", rig.server.base() + "/lists/none.dat"), now);
    rig.controller.open();
    rig.until(
        [&rig] {
            const DownloadRow* done = rig.controller.board().find("romsets:mame2010-core");
            const DownloadRow* failed = rig.controller.board().find("romsets:fbneo-core");
            return done != nullptr && failed != nullptr && done->state == DownloadState::Finished &&
                   failed->state == DownloadState::Failed;
        },
        "both romset lists end on the page");
    const std::vector<app::DownloadsEntry>& entries = rig.controller.entries();
    const auto entry = [&entries](const std::string& key) {
        const auto found = std::ranges::find(entries, key, &app::DownloadsEntry::key);
        if (found == entries.end()) {
            test::fail("the romset list is on the page");
        }
        return *found;
    };
    const app::DownloadsEntry done = entry("romsets:mame2010-core");
    expect(done.title == "Romset list · MAME 2010" && done.source == "Arcade" &&
               done.state == "Finished" && done.ended && done.actions.empty() &&
               done.figures == std::to_string(listing.size()) + " B",
           "a fetched list stays as a finished row with its size and no buttons");
    const app::DownloadsEntry failed = entry("romsets:fbneo-core");
    expect(failed.state == "Failed" && failed.failed &&
               failed.figures.find("HTTP 404") != std::string::npos &&
               failed.figures.ends_with("tried again in 60 min"),
           "a failed list says why and when it is tried again");
    expect(std::ranges::find(rig.said,
                             std::pair<std::string, bool>{"Romset list of MAME 2010 downloaded",
                                                          false}) != rig.said.end() &&
               std::ranges::any_of(rig.said,
                                   [](const std::pair<std::string, bool>& one) {
                                       return one.second &&
                                              one.first.find("HTTP 404") != std::string::npos;
                                   }) &&
               rig.listsEnded >= 1,
           "each end is told to the player and the library is matched again");
    const std::vector<app::DownloadLine> lines = rig.controller.lines();
    expect(std::ranges::any_of(lines,
                               [](const app::DownloadLine& line) {
                                   return line.key == "romsets:fbneo-core" &&
                                          line.state == "failed" &&
                                          line.figures.find("HTTP 404") != std::string::npos;
                               }),
           "the control channel sees the romset rows with their figures");
}

} // namespace

int main() try {
    try {
        const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "downloads_controller";
        std::error_code ec;
        fs::remove_all(root, ec);
        cancelReachesEachOwner(root / "cancel");
        cancelReachesACopy(root / "copy");
        cancelReachesAPairedDevice(root / "elsewhere");
        workshopItemsAreOnThePage(root / "for-a-peer");
        aPairedDeviceInstallsHere(root / "for-a-peer");
        updatesAreATab(root / "updates");
        updateButtonFollowsItsDownload(root / "update-button");
        steamButtonsCallSteam(root / "steam");
        steamRefusalIsSaid(root / "refusal");
        figures();
        romsetListsAreRows(root / "romsets");
        fs::remove_all(root, ec);
        std::puts("downloads_controller: ok");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: unhandled exception: %s\n", error.what());
        return 1;
    }
} catch (...) {
    return opensu::test::escaped();
}
