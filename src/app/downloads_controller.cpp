#include "downloads_controller.hpp"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <memory>
#include <utility>

#include "downloads_screen.hpp"
#include "library/emulator_catalog.hpp"
#include "library/shader_pack.hpp"
#include "library/visual_presets.hpp"
#include "ui/message_text.hpp"
#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

using ui::sizeText;

std::string sourceText(const DownloadRow& row) {
    if (row.kind == DownloadKind::Tool) {
        return "Steam tool";
    }
    if (row.store) {
        const std::string store{library::label(*row.store)};
        return row.kind == DownloadKind::Game && !row.from.empty() ? store + ", from " + row.from
                                                                   : store;
    }
    switch (row.kind) {
    case DownloadKind::Core:
        return "Core";
    case DownloadKind::ShaderPack:
        return "Shaders";
    case DownloadKind::OverlayArt:
        return "Overlays";
    case DownloadKind::RomsetList:
        return "Arcade";
    case DownloadKind::WineRunner:
        return "Wine runner";
    case DownloadKind::LanCopy:
        return "From " + row.from;
    case DownloadKind::LanInstall:
        return "On " + row.from;
    case DownloadKind::Workshop:
        return "Workshop items";
    case DownloadKind::Game:
    case DownloadKind::Tool:
    case DownloadKind::Emulator:
        break;
    }
    return "Emulator";
}

/// Why a fetch failed and when it is tried again.
std::string failureText(const library::roms::RomsetFetch& fetch,
                        library::roms::RomsetLists::Clock::time_point now) {
    const auto minutes =
        std::chrono::ceil<std::chrono::minutes>(std::max(fetch.retryAt - now, {})).count();
    return fetch.error + "  ·  tried again in " + std::to_string(minutes) + " min";
}

DownloadState stateOf(library::roms::RomsetFetch::Phase phase) {
    using Phase = library::roms::RomsetFetch::Phase;
    switch (phase) {
    case Phase::Queued:
        return DownloadState::Queued;
    case Phase::Downloading:
        return DownloadState::Downloading;
    case Phase::Done:
        return DownloadState::Finished;
    case Phase::Failed:
        break;
    }
    return DownloadState::Failed;
}

void join(std::string& out, const std::string& part) {
    if (part.empty()) {
        return;
    }
    out += out.empty() ? part : "  ·  " + part;
}

} // namespace

DownloadsEntry entryOf(const DownloadRow& row) {
    DownloadsEntry entry{.key = row.key,
                         .title = row.title,
                         .source = sourceText(row),
                         .state = row.verify && (row.state == DownloadState::Downloading ||
                                                 row.state == DownloadState::Queued)
                                      ? std::string{"Verifying"}
                                  : row.update && row.state == DownloadState::Downloading
                                      ? std::string{"Updating"}
                                      : std::string{label(row.state)},
                         .fraction = row.fraction,
                         .failed = row.state == DownloadState::Failed,
                         .ended = ended(row.state)};
    if (row.state == DownloadState::Failed || row.state == DownloadState::Cancelled) {
        entry.figures = row.state == DownloadState::Failed ? row.detail : std::string{};
        entry.fraction.reset();
    } else {
        if (const std::optional<int> percent = percentOf(row);
            percent && row.state != DownloadState::Finished) {
            join(entry.figures, std::to_string(*percent) + "%");
        }
        if (row.bytesTotal > 0) {
            join(entry.figures, row.state == DownloadState::Finished
                                    ? sizeText(row.bytesTotal)
                                    : sizeText(row.bytesDone) + " of " + sizeText(row.bytesTotal));
        }
        if (row.bytesPerSecond && row.state == DownloadState::Downloading) {
            join(entry.figures, sizeText(*row.bytesPerSecond) + "/s");
        }
        if (row.secondsLeft && !ended(row.state)) {
            join(entry.figures, ui::timeLeftText(*row.secondsLeft));
        }
        // An install openSU runs says what it waits on before it measures anything.
        if (entry.figures.empty() && !ended(row.state)) {
            entry.figures = row.detail;
        }
    }
    for (const DownloadAction action : actionsFor(row)) {
        entry.actions.emplace_back(label(action));
    }
    return entry;
}

DownloadsController::DownloadsController(gpu2d::ui::Navigator& navigator, const ui::Chrome& chrome,
                                         Sources sources, UpdatesController& updates,
                                         audio::SdlSoundPlayer& sounds, Hooks hooks)
    : navigator_{navigator}, chrome_{chrome}, sources_{std::move(sources)}, updates_{updates},
      sounds_{sounds}, hooks_{std::move(hooks)}, board_{sources_.titles} {
}

DownloadsController::~DownloadsController() {
    if (worker_.joinable()) {
        worker_.join();
    }
}

const gpu2d::ui::Screen* DownloadsController::screen() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    // A screen closed while a press is handled stays on the stack until the press is done; it is
    // no longer open, so asking to open the screen then pushes a new one.
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const DownloadsScreen*>(screen) != nullptr && !screen->closing();
    });
    return found == open.end() ? nullptr : *found;
}

bool DownloadsController::isOpen() const {
    return screen() != nullptr;
}

bool DownloadsController::inFront() const {
    const gpu2d::ui::Screen* shown = screen();
    return shown != nullptr && shown == navigator_.top();
}

void DownloadsController::show(DownloadsPane pane) {
    if (!isOpen()) {
        // input-sound.md 3.4 Open: a panel appears.
        sounds_.play(audio::Effect::Open);
        service();
        pane_ = pane;
        firstFocus_.clear();
        navigator_.push(std::make_unique<DownloadsScreen>(*this, updates_, chrome_));
        return;
    }
    choose(pane);
}

void DownloadsController::choose(DownloadsPane pane) {
    if (pane == pane_) {
        return;
    }
    pane_ = pane;
    if (pane == DownloadsPane::Updates) {
        updates_.checkAll();
    }
    updates_.refresh();
}

void DownloadsController::open(const std::string& key) {
    show(DownloadsPane::Downloads);
    const std::vector<DownloadsEntry>& shown = entries();
    const auto found = std::ranges::find(shown, key, &DownloadsEntry::key);
    if (!key.empty() && found != shown.end() && !found->actions.empty()) {
        // A screen pushed during a press shows only after the press, when a
        // focus asked now would already have gone: it starts there instead.
        firstFocus_ = downloadButtonId(key, 0);
        navigator_.focus(firstFocus_);
    }
}

void DownloadsController::close() {
    const gpu2d::ui::Screen* shown = screen();
    if (shown == nullptr) {
        return;
    }
    // input-sound.md 3.4 Close: the player dismisses a panel.
    sounds_.play(audio::Effect::Close);
    navigator_.closeFrom(*shown);
}

void DownloadsController::service() {
    DownloadsBoard::Sources look;
    look.now = std::chrono::steady_clock::now();
    look.steamReady = sources_.steamReady();
    if (look.steamReady) {
        look.steam = sources_.steamQueue();
    }
    if (std::optional<Installs::Status> install = sources_.installs.status()) {
        look.install = std::move(*install);
    }
    const library::roms::EmulatorCatalog& catalog = sources_.emulators.setup().catalog;
    const auto kindOf = [&catalog](const std::string& id) {
        if (id == library::roms::shaderPackId) {
            return DownloadKind::ShaderPack;
        }
        if (id == library::roms::overlayArtId) {
            return DownloadKind::OverlayArt;
        }
        const library::roms::EmulatorEntry* entry = catalog.find(id);
        return entry != nullptr && entry->builtIn() ? DownloadKind::Core : DownloadKind::Emulator;
    };
    if (const std::optional<EmulatorDownloads::Progress> running = sources_.emulators.progress()) {
        look.emulator = EmulatorLook{running->id,         sources_.emulators.nameOf(running->id),
                                     kindOf(running->id), running->received,
                                     running->total,      running->paused};
    }
    if (const std::optional<EmulatorDownloads::Finished> finished =
            sources_.emulators.lastFinished()) {
        using Outcome = EmulatorDownloads::Finished::Outcome;
        look.emulatorEnded = EmulatorEnd{
            .serial = finished->serial,
            .id = finished->id,
            .name = sources_.emulators.nameOf(finished->id),
            .kind = kindOf(finished->id),
            .state = finished->outcome == Outcome::Installed   ? DownloadState::Finished
                     : finished->outcome == Outcome::Cancelled ? DownloadState::Cancelled
                                                               : DownloadState::Failed,
            .text = finished->text};
    }

    if (const std::optional<WineRunners::Progress> running = sources_.runners.progress()) {
        // Past the transfer the row reads as installing: checking the digest, unpacking.
        const bool moving = running->stage == library::ArchiveStage::Downloading;
        look.runner = EmulatorLook{running->id,
                                   running->name,
                                   DownloadKind::WineRunner,
                                   moving ? running->received : running->total,
                                   running->total,
                                   running->paused};
    }
    if (const std::optional<WineRunners::Finished> finished = sources_.runners.lastFinished()) {
        using Outcome = WineRunners::Finished::Outcome;
        look.runnerEnded = EmulatorEnd{
            .serial = finished->serial,
            .id = finished->id,
            .name = finished->name,
            .kind = DownloadKind::WineRunner,
            .state = finished->outcome == Outcome::Installed   ? DownloadState::Finished
                     : finished->outcome == Outcome::Cancelled ? DownloadState::Cancelled
                                                               : DownloadState::Failed,
            .text = finished->text};
    }

    std::optional<SteamAnswer> answer;
    {
        const std::lock_guard lock{mutex_};
        answer = std::exchange(answer_, std::nullopt);
    }
    if (answer) {
        if (worker_.joinable()) {
            worker_.join();
        }
        asking_ = false;
        if (!answer->refusal.empty()) {
            hooks_.say(answer->refusal, true);
        } else if (answer->action == DownloadAction::Remove) {
            board_.removed(answer->key);
        }
    }

    look.romsetLists = lookAtRomsetLists();
    look.copies = sources_.copies();
    std::ranges::move(sources_.elsewhere(), std::back_inserter(look.copies));
    std::ranges::move(sources_.workshop(), std::back_inserter(look.copies));
    look.installsWaiting = sources_.installs.waiting();
    look.installsPaused = sources_.installs.paused();
    for (const std::string& id : sources_.emulators.waiting()) {
        look.emulatorsWaiting.push_back(
            WaitingLook{.id = id, .name = sources_.emulators.nameOf(id), .kind = kindOf(id)});
    }
    board_.update(look);
    gameJobs_.set(board_.gameJobs());
    showRows();
}

void DownloadsController::showRows() {
    shown_.clear();
    for (const DownloadRow& row : board_.rows()) {
        shown_.push_back(entryOf(row));
    }
}

void DownloadsController::clearEnded() {
    board_.clearEnded();
    showRows();
}

std::vector<RomsetListLook> DownloadsController::lookAtRomsetLists() {
    using Phase = library::roms::RomsetFetch::Phase;
    const library::roms::RomsetLists& lists = sources_.romsetLists;
    const std::uint64_t endedNow = lists.ended();
    std::vector<library::roms::RomsetFetch> fetches = lists.fetches();
    if (endedNow != romsetListsEnded_) {
        romsetListsEnded_ = endedNow;
        for (const library::roms::RomsetFetch& fetch : fetches) {
            const auto before =
                std::ranges::find(romsetFetches_, fetch.id, &library::roms::RomsetFetch::id);
            const bool wasEnded = before != romsetFetches_.end() && before->phase == fetch.phase;
            if (wasEnded || (fetch.phase != Phase::Done && fetch.phase != Phase::Failed)) {
                continue;
            }
            hooks_.say(fetch.phase == Phase::Done ? "Romset list of " + fetch.name + " downloaded"
                                                  : fetch.error,
                       fetch.phase == Phase::Failed);
        }
        hooks_.romsetListsEnded();
    }
    const auto now = library::roms::RomsetLists::Clock::now();
    std::vector<RomsetListLook> looks;
    looks.reserve(fetches.size());
    for (const library::roms::RomsetFetch& fetch : fetches) {
        looks.push_back(RomsetListLook{
            .id = fetch.id,
            .name = fetch.name,
            .state = stateOf(fetch.phase),
            .received = fetch.received,
            .total = fetch.total,
            .detail = fetch.phase == Phase::Failed ? failureText(fetch, now) : std::string{}});
    }
    romsetFetches_ = std::move(fetches);
    return looks;
}

void DownloadsController::press(const std::string& key, std::size_t action) {
    const DownloadRow* row = board_.find(key);
    if (row == nullptr) {
        return;
    }
    const std::vector<DownloadAction> actions = actionsFor(*row);
    if (action < actions.size()) {
        perform(*row, actions[action]);
    }
}

void DownloadsController::perform(const DownloadRow& row, DownloadAction action) {
    if (action == DownloadAction::OpenGame) {
        if (row.store) {
            hooks_.openGame(*row.store, row.id);
        }
        return;
    }
    if (action == DownloadAction::Remove && row.waiting) {
        if (row.store) {
            static_cast<void>(sources_.installs.remove(*row.store, row.id));
        } else {
            sources_.emulators.dequeue(row.id);
        }
        return;
    }
    if (row.store && row.held) {
        if (action == DownloadAction::Resume) {
            if (const std::string refused = sources_.installs.resume(*row.store, row.id);
                !refused.empty()) {
                hooks_.say("Couldn't go on with " + row.title + ". " + ui::sentence(refused), true);
            }
        } else {
            sources_.installs.cancelPaused(*row.store, row.id);
        }
        return;
    }
    if (!row.store && (action == DownloadAction::Pause || action == DownloadAction::Resume)) {
        const bool paused = action == DownloadAction::Pause;
        if (row.kind == DownloadKind::WineRunner) {
            sources_.runners.pause(paused);
        } else {
            sources_.emulators.pause(row.id, paused);
        }
        return;
    }
    if (action == DownloadAction::Pause && !row.inSteamQueue) {
        sources_.installs.pause();
        return;
    }
    if (action == DownloadAction::Cancel) {
        if (row.store) {
            cancelInstall(row);
        } else if (row.kind == DownloadKind::WineRunner) {
            sources_.runners.cancel();
        } else if (row.kind == DownloadKind::LanCopy) {
            sources_.cancelCopy(row.id);
        } else if (row.kind == DownloadKind::LanInstall) {
            sources_.cancelElsewhere(row.id);
        } else if (row.kind == DownloadKind::Workshop) {
            sources_.cancelWorkshop();
        } else {
            sources_.emulators.cancel(row.id);
        }
        return;
    }
    askSteam(row, action);
    // Steam's installer is following this download for openSU; it goes with it.
    if (action == DownloadAction::Remove) {
        cancelInstall(row);
    }
}

void DownloadsController::cancelInstall(const DownloadRow& row) {
    const std::optional<Installs::Status> install = sources_.installs.status();
    if (install && row.store == install->store && install->job.appId == row.id &&
        (install->job.phase == InstallJob::Phase::Running ||
         install->job.phase == InstallJob::Phase::Licence ||
         install->job.phase == InstallJob::Phase::Question)) {
        sources_.installs.cancel();
    }
}

void DownloadsController::cancelInstall(library::Source store, const std::string& id) {
    if (sources_.installs.remove(store, id)) {
        return;
    }
    const std::vector<DownloadRow>& rows = board_.rows();
    const auto row = std::ranges::find_if(rows, [&](const DownloadRow& each) {
        return each.store == store && each.id == id && !app::ended(each.state);
    });
    if (row == rows.end()) {
        // Started since the board was last read.
        cancelInstall(DownloadRow{.store = store, .id = id});
        return;
    }
    // Copied: Steam's answer may take the row off the board.
    const bool inSteamQueue = row->inSteamQueue;
    perform(DownloadRow{*row}, inSteamQueue ? DownloadAction::Remove : DownloadAction::Cancel);
}

void DownloadsController::askSteam(const DownloadRow& row, DownloadAction action) {
    if (asking_) {
        hooks_.say("Steam is still answering", true);
        return;
    }
    asking_ = true;
    steam::Download download{.appId = row.id,
                             .paused = row.state == DownloadState::Paused,
                             .queueIndex = row.queueIndex};
    worker_ = std::jthread{[this, key = row.key, action, download = std::move(download)] {
        steam::DownloadControl& steam = sources_.steam;
        std::string refusal;
        switch (action) {
        case DownloadAction::Pause:
            refusal = steam.pause();
            break;
        case DownloadAction::Resume:
            refusal = steam.resume();
            break;
        case DownloadAction::MoveToTop:
            refusal = steam.moveToTop(download.appId);
            break;
        case DownloadAction::MoveUp:
            refusal = steam.setQueueIndex(download.appId, download.queueIndex - 1);
            break;
        case DownloadAction::MoveDown:
            refusal = steam.setQueueIndex(download.appId, download.queueIndex + 1);
            break;
        case DownloadAction::Remove:
            refusal = steam.remove(download);
            break;
        case DownloadAction::Cancel:
        case DownloadAction::OpenGame:
            break;
        }
        const std::lock_guard lock{mutex_};
        answer_ = SteamAnswer{key, action, std::move(refusal)};
    }};
}

std::vector<DownloadLine> DownloadsController::lines() const {
    std::vector<DownloadLine> out;
    for (const DownloadRow& row : board_.rows()) {
        out.push_back(DownloadLine{.key = row.key,
                                   .title = row.title,
                                   .source = sourceText(row),
                                   .state = std::string{spelling(row.state)},
                                   .percent = percentOf(row),
                                   .figures = entryOf(row).figures});
    }
    return out;
}

} // namespace opensu::app
