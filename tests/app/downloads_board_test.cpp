// The Downloads page's model: every source merged into one list, ordered, with each owner's state
// and actions, ended downloads kept, and the emulator updates on offer.
#include "downloads_board.hpp"
#include "downloads_controller.hpp"
#include "support/test_main.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using opensu::app::DownloadAction;
using opensu::app::DownloadKind;
using opensu::app::DownloadRow;
using opensu::app::DownloadsBoard;
using opensu::app::DownloadState;
using opensu::app::EmulatorEnd;
using opensu::app::EmulatorLook;
using opensu::app::InstallJob;
using opensu::app::Installs;
using opensu::app::WaitingLook;
using opensu::library::Source;
using opensu::steam::Download;
using Phase = InstallJob::Phase;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

DownloadsBoard board() {
    return DownloadsBoard{[](Source store, const std::string& id) -> std::string {
        if (store == Source::Steam && id == "480") {
            return "Spacewar";
        }
        if (store == Source::Steam && id == "70") {
            return "Half-Life";
        }
        return {};
    }};
}

std::vector<std::string> keys(const DownloadsBoard& shown) {
    std::vector<std::string> out;
    for (const DownloadRow& row : shown.rows()) {
        out.push_back(row.key);
    }
    return out;
}

Installs::Status install(Source store, std::string appId, Phase phase, std::uint64_t serial = 1) {
    return Installs::Status{
        .store = store,
        .job = InstallJob::Status{
            .serial = serial, .appId = std::move(appId), .title = "Some Game", .phase = phase}};
}

void testMergesEverySource() {
    DownloadsBoard shown = board();
    Installs::Status epic = install(Source::Epic, "Fortnite", Phase::Running);
    epic.job.fraction = 0.42;
    epic.job.line = "Installing · 42%";
    shown.update({.steamReady = true,
                  .steam = {Download{.appId = "480",
                                     .progress = 0.5,
                                     .active = true,
                                     .queueIndex = 0,
                                     .bytesDone = 5,
                                     .bytesTotal = 10,
                                     .bytesPerSecond = 2,
                                     .updateState = "Downloading"},
                            Download{.appId = "999", .queueIndex = 1}},
                  .install = epic,
                  .emulator = EmulatorLook{.id = "mgba",
                                           .name = "mGBA",
                                           .kind = DownloadKind::Core,
                                           .received = 25,
                                           .total = 100}});
    expect(shown.rows().size() == 4, "one row per download from every source");
    const DownloadRow* steam = shown.find("steam:480");
    expect(steam != nullptr && steam->title == "Spacewar" && steam->store == Source::Steam &&
               steam->state == DownloadState::Downloading && steam->fraction == 0.5 &&
               steam->bytesDone == 5 && steam->bytesTotal == 10 && steam->bytesPerSecond == 2u,
           "Steam's active download carries its title and figures");
    expect(shown.find("steam:999")->title == "Steam app 999",
           "a Steam app the library does not know is named by its id");
    const DownloadRow* store = shown.find("epic:Fortnite");
    expect(store != nullptr && store->title == "Some Game" &&
               store->state == DownloadState::Downloading && store->fraction == 0.42,
           "the store install is listed with its measure");
    const DownloadRow* core = shown.find("emulator:mgba");
    expect(core != nullptr && core->kind == DownloadKind::Core && core->title == "mGBA" &&
               core->fraction == 0.25 && core->state == DownloadState::Downloading,
           "the emulator download is listed with its bytes");
    expect(actionsFor(*core) == std::vector{DownloadAction::Pause, DownloadAction::Cancel},
           "and can be paused");
    shown.update({.emulator = EmulatorLook{.id = "mgba",
                                           .name = "mGBA",
                                           .kind = DownloadKind::Core,
                                           .received = 25,
                                           .total = 100,
                                           .paused = true}});
    core = shown.find("emulator:mgba");
    expect(core != nullptr && core->state == DownloadState::Paused &&
               actionsFor(*core) == std::vector{DownloadAction::Resume, DownloadAction::Cancel},
           "a paused one can go on or be cancelled");
}

void testSteamTitles() {
    std::string later;
    DownloadsBoard shown{[&later](Source store, const std::string& id) -> std::string {
        return store == Source::Steam && id == "960090" ? later : std::string{};
    }};
    const auto queue = [] {
        return std::vector<Download>{
            Download{.appId = "2180100", .name = "Proton Hotfix", .tool = true, .queueIndex = 0},
            Download{.appId = "960090", .name = "Bloons TD 6", .queueIndex = 1},
            Download{.appId = "4183110", .queueIndex = 2}};
    };
    shown.update({.steamReady = true, .steam = queue()});
    const DownloadRow* tool = shown.find("steam:2180100");
    expect(tool->title == "Proton Hotfix" && tool->kind == DownloadKind::Tool &&
               tool->store == Source::Steam,
           "a Steam tool the library leaves out takes Steam's name and is listed as a tool");
    expect(shown.find("steam:960090")->title == "Bloons TD 6" &&
               shown.find("steam:960090")->kind == DownloadKind::Game,
           "a game the library does not know yet takes Steam's name");
    expect(shown.find("steam:4183110")->title == "Steam app 4183110",
           "an app Steam's store has no name for is named by its id");
    later = "Bloons TD 6 (library)";
    shown.update({.steamReady = true, .steam = queue()});
    expect(shown.find("steam:960090")->title == "Bloons TD 6 (library)",
           "a title the library gains later replaces Steam's name");
}

void testSteamTitleNotFrozen() {
    std::string later;
    DownloadsBoard shown{[&later](Source, const std::string&) {
        return later;
    }};
    const std::vector<Download> queue{Download{.appId = "70", .queueIndex = 0}};
    shown.update({.steamReady = true, .steam = queue});
    expect(shown.find("steam:70")->title == "Steam app 70", "no name yet: the app id");
    later = "Half-Life";
    shown.update({.steamReady = true, .steam = queue});
    expect(shown.find("steam:70")->title == "Half-Life",
           "an update seen before the library loaded takes its title once it has one");
}

void testOrdering() {
    DownloadsBoard shown = board();
    shown.update(
        {.steamReady = true,
         .steam = {Download{.appId = "3", .queueIndex = 3}, Download{.appId = "1", .queueIndex = 1},
                   Download{.appId = "9", .paused = true, .queueIndex = -1},
                   Download{.appId = "2", .queueIndex = 2},
                   Download{.appId = "480", .active = true, .queueIndex = 0}}});
    expect(keys(shown) ==
               std::vector<std::string>{"steam:480", "steam:9", "steam:1", "steam:2", "steam:3"},
           "downloading, then paused, then the queue in Steam's order");

    shown.update(
        {.steamReady = true,
         .steam = {Download{.appId = "3", .queueIndex = 1}, Download{.appId = "2", .queueIndex = 2},
                   Download{.appId = "9", .paused = true, .queueIndex = -1},
                   Download{.appId = "1", .active = true, .queueIndex = 0}}});
    expect(keys(shown) ==
               std::vector<std::string>{"steam:1", "steam:9", "steam:3", "steam:2", "steam:480"},
           "the queue follows Steam's new order and a finished download goes after it");
    expect(shown.find("steam:480")->state == DownloadState::Finished &&
               shown.find("steam:480")->fraction == 1.0,
           "a download Steam takes off its queue has finished");

    shown.update({.steamReady = true, .steam = {Download{.appId = "9", .paused = true}}});
    expect(keys(shown) ==
               std::vector<std::string>{"steam:9", "steam:1", "steam:2", "steam:3", "steam:480"},
           "ended downloads stay listed, latest first");
}

void testSteamStates() {
    DownloadsBoard shown = board();
    shown.update(
        {.steamReady = true,
         .steam = {
             Download{.appId = "1", .active = true, .queueIndex = 0, .updateState = "Verifying"},
             Download{.appId = "2", .paused = true, .queueIndex = -1},
             Download{.appId = "3", .queueIndex = 1}}});
    expect(shown.find("steam:1")->state == DownloadState::Installing,
           "Steam past the transfer is installing");
    expect(shown.find("steam:1")->update, "an active download not marked install is an update");
    expect(shown.find("steam:2")->state == DownloadState::Paused,
           "a download out of the queue is paused");
    expect(shown.find("steam:3")->state == DownloadState::Queued, "a waiting download is queued");

    shown.update({.steamReady = true,
                  .steam = {Download{.appId = "1", .paused = true, .queueIndex = 0},
                            Download{.appId = "3", .queueIndex = 1}}});
    expect(shown.find("steam:1")->state == DownloadState::Paused,
           "the head of a paused queue is paused");
}

void testSteamActions() {
    DownloadsBoard shown = board();
    shown.update(
        {.steamReady = true,
         .steam = {Download{.appId = "1", .active = true, .queueIndex = 0},
                   Download{.appId = "2", .queueIndex = 1}, Download{.appId = "3", .queueIndex = 2},
                   Download{.appId = "4", .queueIndex = 3},
                   Download{.appId = "5", .paused = true, .queueIndex = -1}}});
    using A = DownloadAction;
    expect(actionsFor(*shown.find("steam:1")) == std::vector{A::Pause},
           "the active download pauses the queue, and is not removed while it moves");
    expect(actionsFor(*shown.find("steam:2")) == std::vector{A::MoveToTop, A::MoveDown, A::Remove},
           "the next in line goes to the top or down");
    expect(actionsFor(*shown.find("steam:3")) ==
               std::vector{A::MoveToTop, A::MoveUp, A::MoveDown, A::Remove},
           "the middle of the queue moves both ways");
    expect(actionsFor(*shown.find("steam:4")) == std::vector{A::MoveToTop, A::MoveUp, A::Remove},
           "the last in line does not move down");
    expect(actionsFor(*shown.find("steam:5")) == std::vector{A::MoveToTop, A::Remove},
           "a paused download out of the queue is started or removed");

    shown.update(
        {.steamReady = true, .steam = {Download{.appId = "1", .paused = true, .queueIndex = 0}}});
    expect(actionsFor(*shown.find("steam:1")) == std::vector{A::Resume, A::Remove},
           "the paused head resumes the queue or is removed");
    expect(actionsFor(*shown.find("steam:2")).empty(), "a finished download has no actions");
}

void testGamePage() {
    DownloadsBoard shown = board();
    shown.update({.steamReady = true,
                  .steam = {Download{.appId = "480", .active = true, .queueIndex = 0},
                            Download{.appId = "9", .queueIndex = 1}},
                  .emulator = EmulatorLook{.id = "ppsspp", .name = "PPSSPP"}});
    using A = DownloadAction;
    expect(actionsFor(*shown.find("steam:480")) == std::vector{A::Pause, A::OpenGame},
           "a game the library lists opens its page");
    expect(actionsFor(*shown.find("steam:9")) == std::vector{A::MoveToTop, A::Remove},
           "a game the library does not list has no page");
    expect(std::ranges::none_of(actionsFor(*shown.find("emulator:ppsspp")),
                                [](A action) {
                                    return action == A::OpenGame;
                                }),
           "an emulator's download has no game page");
    shown.update({.install = install(Source::Steam, "70", Phase::Done)});
    expect(actionsFor(*shown.find("steam:70")) == std::vector{A::OpenGame},
           "a finished install still opens its game's page");
    expect(label(A::OpenGame) == "Game page", "the button says where it goes");
}

void testInstallStates() {
    DownloadsBoard shown = board();
    shown.update({.install = install(Source::Gog, "1207", Phase::Running)});
    const DownloadRow* waiting = shown.find("gog:1207");
    expect(waiting != nullptr && waiting->state == DownloadState::Queued &&
               actionsFor(*waiting) == std::vector{DownloadAction::Cancel},
           "an install not yet measured is queued and can be cancelled");
    Installs::Status measured = install(Source::Gog, "1207", Phase::Running);
    measured.job.fraction = 0.1;
    shown.update({.install = measured});
    expect(shown.find("gog:1207")->state == DownloadState::Downloading,
           "a measured install is downloading");

    Installs::Status failed = install(Source::Gog, "1207", Phase::Failed);
    failed.job.failure = "Not enough disk space";
    failed.job.line = "Install failed";
    shown.update({.install = failed});
    const DownloadRow* over = shown.find("gog:1207");
    expect(over->state == DownloadState::Failed && over->detail == "Not enough disk space" &&
               actionsFor(*over).empty(),
           "a failed install says why and has no actions");

    shown.update({.install = install(Source::Epic, "Fortnite", Phase::Cancelled, 2)});
    expect(shown.find("epic:Fortnite")->state == DownloadState::Cancelled &&
               shown.find("gog:1207")->state == DownloadState::Failed,
           "each install keeps its own ending");
    expect(keys(shown) == std::vector<std::string>{"epic:Fortnite", "gog:1207"},
           "the latest ending comes first");

    shown.update({.install = install(Source::Epic, "Fortnite", Phase::Done, 3)});
    expect(shown.find("epic:Fortnite")->state == DownloadState::Finished &&
               shown.find("epic:Fortnite")->fraction == 1.0,
           "the same game installed again is listed once, finished");
}

void testPausedInstall() {
    DownloadsBoard shown = board();
    Installs::Status running = install(Source::Epic, "Fortnite", Phase::Running);
    running.job.fraction = 0.25;
    running.job.transfer = {
        .done = 1'000'000, .total = 4'000'000, .perSecond = {}, .secondsLeft = 90};
    running.pausable = true;
    shown.update({.install = running});
    expect(actionsFor(*shown.find("epic:Fortnite")) ==
                   std::vector{DownloadAction::Pause, DownloadAction::Cancel} &&
               shown.amounts("epic:Fortnite") == "1.0 MB of 4.0 MB  ·  2 min left",
           "an install that can go on later has Pause, and says its bytes and time left");
    Installs::Status nearby = running;
    nearby.job.from = "Desk";
    shown.update({.install = nearby});
    expect(shown.amounts("epic:Fortnite") == "1.0 MB of 4.0 MB  ·  2 min left  ·  from Desk" &&
               opensu::app::entryOf(*shown.find("epic:Fortnite")).source == "Epic, from Desk",
           "one whose files a paired device gives names it");

    Installs::Status stopped = running;
    stopped.job.phase = Phase::Paused;
    const opensu::app::Installs::Paused held{
        .job = {.store = Source::Epic, .id = "Fortnite", .title = "Fortnite"},
        .status = stopped.job};
    shown.update({.install = stopped, .installsPaused = {held}});
    const DownloadRow* row = shown.find("epic:Fortnite");
    expect(row->state == DownloadState::Paused && row->fraction == 0.25 &&
               row->bytesDone == 1'000'000 && shown.figure("epic:Fortnite") == "Paused" &&
               actionsFor(*row) == std::vector{DownloadAction::Resume, DownloadAction::Cancel},
           "a paused install keeps how far it is and has Resume and Cancel");
}

/// An emulator download's owner gives its bytes and no rate.
void testMeasuredPace() {
    DownloadsBoard shown = board();
    const std::chrono::steady_clock::time_point start{std::chrono::seconds{100}};
    const auto look = [&](int second, std::uint64_t received) {
        shown.update({.now = start + std::chrono::seconds{second},
                      .emulator = EmulatorLook{.id = "mgba",
                                               .name = "mGBA",
                                               .kind = DownloadKind::Core,
                                               .received = received,
                                               .total = 1000}});
        return *shown.find("emulator:mgba");
    };
    expect(!look(0, 100).bytesPerSecond && !look(1, 200).bytesPerSecond,
           "no rate is said before it is measured");
    const DownloadRow measured = look(2, 300);
    expect(measured.bytesPerSecond == 100U && measured.secondsLeft == 7,
           "the rate and the time left are worked out from the bytes moved");
    expect(look(3, 400).bytesPerSecond == 100U, "the rate stays between measurements");
}

void testUninstallStates() {
    DownloadsBoard shown = board();
    Installs::Status removing = install(Source::Gog, "1207", Phase::Running, 4);
    removing.work = Installs::Work::Uninstall;
    removing.job.line = "Removing its files";
    shown.update({.install = removing});
    const DownloadRow* row = shown.find("gog:1207");
    expect(row != nullptr && row->state == DownloadState::Uninstalling && !row->fraction &&
               row->detail == "Removing its files",
           "a running uninstall is listed as uninstalling");
    expect(actionsFor(*row).empty(), "an uninstall has no Cancel");

    removing.job.phase = Phase::Done;
    shown.update({.install = removing});
    row = shown.find("gog:1207");
    expect(row->state == DownloadState::Uninstalled && !row->fraction && ended(row->state) &&
               actionsFor(*row).empty(),
           "a done uninstall ends uninstalled, with no bar and no buttons");
    expect(spelling(DownloadState::Uninstalling) == "uninstalling" &&
               spelling(DownloadState::Uninstalled) == "uninstalled",
           "both states have a spelling for the control channel");

    removing.job.phase = Phase::Failed;
    removing.job.failure = "cannot delete it";
    removing.job.serial = 5;
    shown.update({.install = removing});
    expect(shown.find("gog:1207")->state == DownloadState::Failed &&
               shown.find("gog:1207")->detail == "cannot delete it",
           "a failed uninstall says why");
}

void testUpdateStates() {
    DownloadsBoard shown = board();
    Installs::Status updating = install(Source::Epic, "Fortnite", Phase::Running, 6);
    updating.work = Installs::Work::Update;
    updating.job.fraction = 0.5;
    shown.update({.install = updating});
    const DownloadRow* row = shown.find("epic:Fortnite");
    expect(row != nullptr && row->update && row->state == DownloadState::Downloading &&
               actionsFor(*row) == std::vector{DownloadAction::Cancel},
           "a store update " OPENSU_DISPLAY_NAME " runs is listed as an update with Cancel");
    updating.job.phase = Phase::Done;
    shown.update({.install = updating});
    expect(shown.find("epic:Fortnite")->state == DownloadState::Finished,
           "a done update ends finished");

    // Steam runs its own update: its queue's row carries it while the job follows it.
    Installs::Status queued = install(Source::Steam, "480", Phase::Running, 7);
    queued.work = Installs::Work::Update;
    shown.update({.steamReady = true, .install = queued});
    expect(shown.find("steam:480") != nullptr, "asking Steam shows the row");
    shown.update({.steamReady = true,
                  .steam = {Download{.appId = "480", .active = true, .queueIndex = 0}},
                  .install = queued});
    expect(shown.find("steam:480") != nullptr &&
               shown.find("steam:480")->state == DownloadState::Downloading &&
               shown.find("steam:480")->inSteamQueue,
           "Steam's queue row carries it");
    queued.job.phase = Phase::Done;
    shown.update({.steamReady = true, .install = queued});
    expect(shown.find("steam:480")->state == DownloadState::Finished,
           "and finishes when Steam has applied it");

    Installs::Status dropped = install(Source::Steam, "620", Phase::Failed, 8);
    dropped.work = Installs::Work::Update;
    dropped.job.failure = "Steam took it off its download queue";
    const std::vector<Download> outOfQueue{Download{.appId = "620", .queueIndex = -1}};
    for (int tick = 0; tick < 2; ++tick) {
        shown.update({.steamReady = true, .steam = outOfQueue, .install = dropped});
        expect(shown.find("steam:620")->state == DownloadState::Failed &&
                   shown.find("steam:620")->detail == "Steam took it off its download queue",
               "one Steam dropped keeps saying why while Steam lists it out of its queue");
    }
}

void testSteamInstallJoinsItsQueueRow() {
    DownloadsBoard shown = board();
    shown.update({.steamReady = true, .install = install(Source::Steam, "480", Phase::Licence)});
    expect(shown.find("steam:480")->state == DownloadState::Queued &&
               actionsFor(*shown.find("steam:480")) ==
                   std::vector{DownloadAction::Cancel, DownloadAction::OpenGame},
           "Steam's installer before its download is queued is cancelled "
           "through " OPENSU_DISPLAY_NAME);
    shown.update({.steamReady = true,
                  .steam = {Download{.appId = "480", .active = true, .queueIndex = 0}},
                  .install = install(Source::Steam, "480", Phase::Done)});
    expect(shown.rows().size() == 1 &&
               shown.find("steam:480")->state == DownloadState::Downloading &&
               shown.find("steam:480")->inSteamQueue,
           "once Steam queues it the install and the download are one row");
    shown.update({.steamReady = true, .install = install(Source::Steam, "480", Phase::Done)});
    expect(shown.find("steam:480")->state == DownloadState::Finished,
           "the row finishes when Steam's queue lets it go");
}

void testSteamUnreadable() {
    DownloadsBoard shown = board();
    shown.update({.steamReady = true, .steam = {Download{.appId = "480", .queueIndex = 1}}});
    shown.update({.steamReady = false});
    expect(shown.rows().empty(), "a Steam download is dropped, not finished, when Steam goes");
}

void testRemoved() {
    DownloadsBoard shown = board();
    const std::vector<Download> queue{Download{.appId = "480", .active = true, .queueIndex = 0},
                                      Download{.appId = "70", .queueIndex = 1}};
    shown.update({.steamReady = true, .steam = queue});
    shown.removed("steam:70");
    expect(shown.find("steam:70") == nullptr, "a removed download leaves the list at once");
    shown.update({.steamReady = true, .steam = queue});
    expect(shown.find("steam:70") == nullptr, "and stays off while Steam still lists it");
    shown.update({.steamReady = true, .steam = {queue[0]}});
    shown.update({.steamReady = true, .steam = queue});
    expect(shown.find("steam:70") != nullptr && shown.find("steam:70")->title == "Half-Life",
           "queued again after Steam let it go, it is listed again");
}

void testEmulatorEnds() {
    DownloadsBoard shown = board();
    shown.update({.emulator = EmulatorLook{.id = "ppsspp", .name = "PPSSPP", .total = 0}});
    const DownloadRow* unsized = shown.find("emulator:ppsspp");
    expect(unsized->kind == DownloadKind::Emulator && !unsized->fraction &&
               unsized->state == DownloadState::Downloading &&
               actionsFor(*unsized) == std::vector{DownloadAction::Pause, DownloadAction::Cancel},
           "an emulator of unknown size downloads unmeasured and can be stopped or cancelled");
    shown.update(
        {.emulator = EmulatorLook{.id = "ppsspp", .name = "PPSSPP", .received = 10, .total = 10}});
    expect(shown.find("emulator:ppsspp")->state == DownloadState::Installing,
           "all bytes in, it is being installed");
    const EmulatorEnd end{.serial = 1,
                          .id = "ppsspp",
                          .name = "PPSSPP",
                          .state = DownloadState::Cancelled,
                          .text = "PPSSPP download cancelled"};
    shown.update({.emulatorEnded = end});
    expect(shown.find("emulator:ppsspp")->state == DownloadState::Cancelled,
           "a cancelled emulator download is listed as cancelled");
    shown.update(
        {.emulator = EmulatorLook{.id = "ppsspp", .name = "PPSSPP"}, .emulatorEnded = end});
    expect(shown.find("emulator:ppsspp")->state == DownloadState::Downloading,
           "downloading it again revives the row, whatever ended before");
    shown.update({.emulatorEnded = end});
    expect(shown.find("emulator:ppsspp")->state == DownloadState::Downloading,
           "an old ending is not applied twice");
    shown.update({.emulatorEnded = EmulatorEnd{.serial = 2,
                                               .id = "ppsspp",
                                               .name = "PPSSPP",
                                               .state = DownloadState::Failed,
                                               .text = "PPSSPP was not installed: no space"}});
    expect(shown.find("emulator:ppsspp")->state == DownloadState::Failed &&
               shown.find("emulator:ppsspp")->detail == "PPSSPP was not installed: no space",
           "a new ending is");
}

void testLabels() {
    expect(label(DownloadAction::MoveToTop) == "Download now" &&
               label(DownloadAction::Cancel) == "Cancel",
           "actions read as Steam's page names them");
    expect(spelling(DownloadState::Installing) == "installing" &&
               label(DownloadState::Installing) == "Installing",
           "states have a label and a spelling");
    expect(ended(DownloadState::Cancelled) && !ended(DownloadState::Paused), "what is over");
}

void testCopies() {
    using opensu::app::CopyLook;
    DownloadsBoard shown = board();
    const auto look = [](DownloadState state, std::uint64_t done) {
        return CopyLook{.id = "copy:pc:steam:504230",
                        .title = "Celeste",
                        .from = "Fedora",
                        .state = state,
                        .done = done,
                        .total = 400};
    };
    shown.update({.copies = {look(DownloadState::Downloading, 100)}});
    const DownloadRow* row = shown.find("peer:copy:pc:steam:504230");
    expect(row != nullptr && row->kind == DownloadKind::LanCopy && row->from == "Fedora" &&
               row->fraction == 0.25 && row->bytesDone == 100 && row->bytesTotal == 400,
           "a copy from a paired " OPENSU_DISPLAY_NAME
           " is a row with its bytes over the whole game");
    expect(opensu::app::actionsFor(*row) == std::vector{DownloadAction::Cancel},
           "a copy under way can be cancelled");
    shown.update({.copies = {look(DownloadState::Installing, 400)}});
    expect(opensu::app::actionsFor(*shown.find("peer:copy:pc:steam:504230")).empty(),
           "a copy its store takes over has no Cancel");
    shown.update({.copies = {look(DownloadState::Downloading, 200)}});
    shown.update({});
    expect(shown.find("peer:copy:pc:steam:504230")->state == DownloadState::Cancelled,
           "a copy dropped while it ran reads as cancelled");
}

void testElsewhere() {
    using opensu::app::CopyLook;
    DownloadsBoard shown = board();
    CopyLook look{.kind = DownloadKind::LanInstall,
                  .id = "fedora:steam:1472560",
                  .title = "I Am Fish",
                  .from = "Fedora",
                  .state = DownloadState::Downloading,
                  .fraction = 0.42,
                  .bytesPerSecond = 1000,
                  .secondsLeft = 60};
    shown.update({.copies = {look}});
    const std::string key = opensu::app::elsewhereKey(look.id);
    const DownloadRow* row = shown.find(key);
    expect(row != nullptr && row->kind == DownloadKind::LanInstall && row->from == "Fedora" &&
               row->fraction == 0.42 && row->bytesPerSecond == 1000 && row->secondsLeft == 60,
           "an install on a paired " OPENSU_DISPLAY_NAME " is a row with its device's figures");
    expect(opensu::app::actionsFor(*row) == std::vector{DownloadAction::Cancel},
           "one under way can be cancelled");
    look.state = DownloadState::Finished;
    shown.update({.copies = {look}});
    shown.update({});
    expect(shown.find(key)->state == DownloadState::Finished &&
               opensu::app::actionsFor(*shown.find(key)).empty(),
           "one that ended stays listed, without a button");
}

void testRomsetLists() {
    using opensu::app::RomsetListLook;
    DownloadsBoard shown = board();
    const auto look = [](std::string id, DownloadState state, std::uint64_t received,
                         std::uint64_t total, std::string detail = {}) {
        std::string name = "Core " + id;
        return RomsetListLook{.id = std::move(id),
                              .name = std::move(name),
                              .state = state,
                              .received = received,
                              .total = total,
                              .detail = std::move(detail)};
    };
    shown.update({.romsetLists = {look("a", DownloadState::Downloading, 25, 100),
                                  look("b", DownloadState::Queued, 0, 0)}});
    const DownloadRow* a = shown.find("romsets:a");
    expect(a != nullptr && a->kind == DownloadKind::RomsetList &&
               a->title == "Romset list · Core a" && a->state == DownloadState::Downloading &&
               a->fraction == 0.25 && a->bytesDone == 25 && a->bytesTotal == 100,
           "a romset list downloading is a row with its bytes");
    expect(opensu::app::actionsFor(*a).empty(), "a romset list has no buttons");
    expect(shown.find("romsets:b")->state == DownloadState::Queued, "a waiting list is queued");
    shown.update({.romsetLists = {look("a", DownloadState::Queued, 0, 0),
                                  look("b", DownloadState::Queued, 0, 0),
                                  look("c", DownloadState::Queued, 0, 0)}});
    shown.update({.romsetLists = {look("c", DownloadState::Queued, 0, 0),
                                  look("b", DownloadState::Queued, 0, 0),
                                  look("a", DownloadState::Queued, 0, 0)}});
    expect(shown.rows()[0].key == "romsets:c" && shown.rows()[2].key == "romsets:a",
           "waiting lists are in the order they are fetched in");
    shown = board();
    shown.update({.romsetLists = {look("a", DownloadState::Downloading, 25, 100),
                                  look("b", DownloadState::Queued, 0, 0)}});

    shown.update({.romsetLists = {look("a", DownloadState::Downloading, 100, 100),
                                  look("b", DownloadState::Downloading, 0, 0)}});
    expect(shown.find("romsets:a")->state == DownloadState::Installing,
           "a list fully received is being read");

    shown.update({.romsetLists = {look("a", DownloadState::Finished, 100, 100),
                                  look("b", DownloadState::Failed, 0, 0, "HTTP 404")}});
    shown.update({.romsetLists = {look("a", DownloadState::Finished, 100, 100),
                                  look("b", DownloadState::Failed, 0, 0, "HTTP 404")}});
    expect(shown.rows().size() == 2 && shown.rows()[0].state == DownloadState::Finished &&
               shown.rows()[1].key == "romsets:b" && shown.rows()[1].detail == "HTTP 404",
           "ended lists stay, a failure with its reason");
}

} // namespace

void testWaitingRows() {
    DownloadsBoard shown = board();
    const Installs::Waiting next{.store = Source::Epic,
                                 .work = Installs::Work::Update,
                                 .id = "Fortnite",
                                 .title = "Fortnite"};
    const Installs::Waiting last{
        .store = Source::Gog, .work = Installs::Work::Install, .id = "1207", .title = "Gog game"};
    shown.update({.install = install(Source::Epic, "Running", Phase::Running),
                  .installsWaiting = {next, last},
                  .emulatorsWaiting = {WaitingLook{.id = "eden", .name = "Eden"}}});
    expect(keys(shown) == std::vector<std::string>{"epic:Running", "epic:Fortnite", "gog:1207",
                                                   "emulator:eden"},
           "the waiting jobs list after the running one, in their queue's order");
    const DownloadRow* row = shown.find("epic:Fortnite");
    expect(row != nullptr && row->state == DownloadState::Queued && row->waiting && row->update,
           "a waiting update shows as Queued");
    expect(actionsFor(*row) ==
                   std::vector<DownloadAction>{DownloadAction::Remove, DownloadAction::OpenGame} ||
               actionsFor(*row) == std::vector<DownloadAction>{DownloadAction::Remove},
           "its button is Remove");
    const DownloadsBoard::GameJobs jobs = shown.gameJobs();
    expect(jobs.contains("epic:Running") && !jobs.contains("emulator:eden") &&
               jobs.at("epic:Fortnite") ==
                   DownloadsBoard::GameJob{.update = true, .verify = false, .figure = "Queued"},
           "each game's job is listed for its page, an emulator's download is not");
    expect(shown.updating("epic:Fortnite") && shown.figure("epic:Fortnite") == "Queued",
           "its game's button shows Queued");

    shown.update(
        {.install = install(Source::Epic, "Running", Phase::Running), .installsWaiting = {last}});
    expect(shown.find("epic:Fortnite") == nullptr && shown.find("emulator:eden") == nullptr,
           "a job taken off its queue leaves the list");
}

/// Clear finished takes ended rows off; the same end read again stays off, a new run comes back.
void testClearEnded() {
    DownloadsBoard shown = board();
    shown.update({.install = install(Source::Epic, "Fortnite", Phase::Done, 1)});
    expect(shown.anyEnded() && keys(shown) == std::vector<std::string>{"epic:Fortnite"},
           "a finished install is listed");
    shown.clearEnded();
    expect(shown.rows().empty() && !shown.anyEnded(), "Clear finished takes it off");
    shown.update({.install = install(Source::Epic, "Fortnite", Phase::Done, 1)});
    expect(shown.rows().empty(), "the same end read again stays cleared");
    shown.update({.install = install(Source::Epic, "Fortnite", Phase::Running, 2)});
    expect(keys(shown) == std::vector<std::string>{"epic:Fortnite"}, "a new run is listed");
    shown.update({.install = install(Source::Epic, "Fortnite", Phase::Done, 2)});
    expect(shown.anyEnded() && keys(shown) == std::vector<std::string>{"epic:Fortnite"},
           "its end is listed again");
}

int main() try {
    testMergesEverySource();
    testSteamTitles();
    testSteamTitleNotFrozen();
    testOrdering();
    testSteamStates();
    testSteamActions();
    testGamePage();
    testInstallStates();
    testPausedInstall();
    testMeasuredPace();
    testUninstallStates();
    testUpdateStates();
    testSteamInstallJoinsItsQueueRow();
    testSteamUnreadable();
    testRemoved();
    testEmulatorEnds();
    testLabels();
    testRomsetLists();
    testCopies();
    testElsewhere();
    testWaitingRows();
    testClearEnded();
    std::printf("downloads_board: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
