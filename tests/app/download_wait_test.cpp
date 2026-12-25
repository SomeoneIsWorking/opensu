// The card Play opens on a game that still downloads: Wine before the game, the game's own figures,
// Play once it can start, a failure with Try again, and what Hide and Cancel do. And what
// Android's notification says of the same downloads.
#include "download_hold.hpp"
#include "download_wait.hpp"

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using app::DownloadKind;
using app::DownloadRow;
using app::DownloadsBoard;
using app::DownloadState;
using app::EmulatorEnd;
using app::EmulatorLook;
using app::InstallJob;
using app::Installs;
using gpu2d::ui::Action;
using library::Source;
using test::expect;

constexpr std::uint64_t megabyte = 1'000'000;

struct Rig {
    Rig() {
        game.id = "steam:3330";
        game.source = Source::Steam;
        game.sourceId = "3330";
        game.title = "Zuma Deluxe";
    }

    void frame() {
        board.update(sources);
        wait.service();
        ui.frame(1.0);
    }
    void press(Action action) {
        ui.navigator.act(action);
        ui.frame(1.0);
    }
    /// Wine at 27 of 273 MB, and the game queued behind it.
    void wineComesFirst() {
        sources.runner = EmulatorLook{.id = "ge-proton",
                                      .name = "Wine 11.22-2",
                                      .kind = DownloadKind::WineRunner,
                                      .received = 27 * megabyte,
                                      .total = 270 * megabyte};
        sources.installsWaiting = {Installs::Waiting{.store = Source::Steam,
                                                     .work = Installs::Work::Install,
                                                     .id = "3330",
                                                     .title = "Zuma Deluxe"}};
        frame();
    }

    test::InterfaceRig ui;
    audio::SdlSoundPlayer sounds;
    library::Game game;
    bool lacksWine{true};
    std::vector<std::string> did;
    DownloadsBoard::Sources sources;
    DownloadsBoard board{[](Source, const std::string&) {
        return std::string{"Zuma Deluxe"};
    }};
    app::DownloadWait wait{ui.navigator, board, sounds,
                           app::DownloadWait::Hooks{.find =
                                                        [this](const std::string&) {
                                                            return std::optional{game};
                                                        },
                                                    .lacksWine =
                                                        [this](const library::Game&) {
                                                            return lacksWine;
                                                        },
                                                    .play =
                                                        [this](const library::Game&) {
                                                            did.emplace_back("play");
                                                        },
                                                    .again =
                                                        [this](const library::Game&) {
                                                            did.emplace_back("again");
                                                        },
                                                    .cancel =
                                                        [this](const library::Game&) {
                                                            did.emplace_back("cancel");
                                                        }}};
};

void wineComesBeforeTheGame() {
    Rig rig;
    expect(!rig.wait.waitsFor(rig.game), "a game nothing downloads for is not waited for");
    rig.wineComesFirst();
    expect(rig.wait.waitsFor(rig.game), "queued behind Wine, the game is on its way");
    rig.wait.open(rig.game);
    rig.frame();
    const ui::ProgressCard wine = rig.wait.card();
    expect(rig.wait.isOpen() && wine.title == "Zuma Deluxe" &&
               wine.line.starts_with("Downloading Wine 11.22-2 first  ·  10%"),
           "the card says Wine comes first and how far it is");
    expect(wine.fraction && *wine.fraction > 0.09f && *wine.fraction < 0.11f && wine.barWithChoices,
           "with its bar over the buttons");
    expect(rig.ui.navigator.focused() == "wait/hide", "Hide has the focus");

    rig.sources.runner.reset();
    rig.sources.installsWaiting.clear();
    rig.lacksWine = false;
    rig.sources.install =
        Installs::Status{.store = Source::Steam,
                         .job = InstallJob::Status{.serial = 1,
                                                   .appId = "3330",
                                                   .title = "Zuma Deluxe",
                                                   .phase = InstallJob::Phase::Running,
                                                   .fraction = 0.5}};
    rig.frame();
    expect(rig.wait.card().line.starts_with("Downloading  ·  50%"),
           "the same card goes on with the game");

    rig.sources.install->job.phase = InstallJob::Phase::Done;
    rig.frame();
    expect(rig.wait.card().line == "Finishing", "the library has yet to list it");
    rig.game.installed = true;
    rig.frame();
    expect(rig.wait.card().line == "Ready to play", "then it can start");
    rig.ui.frame(1.0);
    rig.press(Action::Accept);
    expect(rig.did == std::vector<std::string>{"play"} && !rig.wait.isOpen(), "and Play starts it");
}

void hideLeavesTheDownloadAndCancelEndsIt() {
    Rig rig;
    rig.wineComesFirst();
    rig.wait.open(rig.game);
    rig.frame();
    rig.press(Action::Back);
    expect(!rig.wait.isOpen() && rig.did.empty(), "Back hides the card");
    rig.wait.open(rig.game);
    rig.frame();
    rig.press(Action::Accept);
    expect(!rig.wait.isOpen() && rig.did.empty(), "so does Hide");
    rig.wait.open(rig.game);
    rig.frame();
    rig.press(Action::Right);
    rig.press(Action::Accept);
    expect(!rig.wait.isOpen() && rig.did == std::vector<std::string>{"cancel"},
           "Cancel download ends it");
}

void aGameWithoutWineDoesNotWaitForIt() {
    Rig rig;
    rig.wineComesFirst();
    library::Game other{.id = "roms:tekken"};
    other.installed = true;
    expect(!rig.wait.waitsFor(other), "a game that needs no Wine starts while Wine downloads");
    other.windowsInstall = true;
    expect(rig.wait.waitsFor(other), "a Windows game waits for it");
}

void aFailureSaysWhyAndIsTriedAgain() {
    Rig rig;
    rig.game.installed = true;
    rig.game.windowsInstall = true;
    rig.sources.runner =
        EmulatorLook{.id = "ge-proton", .name = "Wine 11.22-2", .kind = DownloadKind::WineRunner};
    rig.frame();
    expect(rig.wait.waitsFor(rig.game), "an installed game waits for its Wine");
    rig.wait.open(rig.game);
    rig.sources.runner.reset();
    rig.sources.runnerEnded = EmulatorEnd{.serial = 1,
                                          .id = "ge-proton",
                                          .name = "Wine 11.22-2",
                                          .kind = DownloadKind::WineRunner,
                                          .state = DownloadState::Failed,
                                          .text = "the network is down"};
    rig.frame();
    expect(rig.wait.card().line.find("the network is down") != std::string::npos,
           "the card says why");
    rig.press(Action::Accept);
    expect(rig.wait.isOpen() && rig.did == std::vector<std::string>{"again"},
           "Try again asks for it and the card stays");
}

void theNotificationSaysWhatMovesHere() {
    Rig rig;
    rig.wineComesFirst();
    const std::optional<app::DownloadNotice> notice = app::noticeOf(rig.board.rows());
    expect(notice && notice->text.starts_with("Wine 11.22-2  ·  10%") &&
               notice->text.ends_with("1 more") && notice->permille == 100,
           "it names the download, how far it is and how many follow");

    const DownloadRow list{.key = "romsets:x",
                           .kind = DownloadKind::RomsetList,
                           .title = "Romset list",
                           .state = DownloadState::Downloading};
    expect(!app::noticeOf({list}), "a list openSU fetches on its own is not announced");
    const DownloadRow paused{.key = "steam:1", .title = "A", .state = DownloadState::Paused};
    const DownloadRow queued{.key = "steam:2", .title = "B", .state = DownloadState::Queued};
    expect(!app::noticeOf({paused, queued}), "nothing moves behind a paused download");
    expect(!app::noticeOf({}), "and without downloads there is none");
}

} // namespace

int main() try {
    wineComesBeforeTheGame();
    hideLeavesTheDownloadAndCancelEndsIt();
    aGameWithoutWineDoesNotWaitForIt();
    aFailureSaysWhyAndIsTriedAgain();
    theNotificationSaysWhatMovesHere();
    std::printf("download_wait: all checks passed\n");
    return 0;
} catch (...) {
    return test::escaped();
}
