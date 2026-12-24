#include "downloads_board.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <tuple>

#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

using Phase = InstallJob::Phase;

/// Steam's update states that move bytes (its downloads page shows the rate for these); "None"
/// and "Starting" come before the first byte.
constexpr std::array<std::string_view, 6> transferStates{"Downloading", "Updating", "Transferring",
                                                         "Preloading",  "Starting", "None"};

std::string keyOf(library::Source store, const std::string& id) {
    switch (store) {
    case library::Source::Steam:
        return "steam:" + id;
    case library::Source::Epic:
        return "epic:" + id;
    case library::Source::Gog:
        return "gog:" + id;
    case library::Source::Own:
        return "own:" + id;
    case library::Source::Remote:
        return "lan:" + id;
    case library::Source::Rom:
        break;
    }
    return "rom:" + id;
}

std::string runnerKey(const std::string& id) {
    return "wine:" + id;
}

std::string romsetListKey(const std::string& id) {
    return "romsets:" + id;
}

std::string copyKey(const CopyLook& copy) {
    switch (copy.kind) {
    case DownloadKind::LanInstall:
        return elsewhereKey(copy.id);
    case DownloadKind::Workshop:
        return "workshop:" + copy.id;
    default:
        return "peer:" + copy.id;
    }
}

/// A row fed by a `CopyLook`.
bool fromLook(DownloadKind kind) {
    return kind == DownloadKind::LanCopy || kind == DownloadKind::LanInstall ||
           kind == DownloadKind::Workshop;
}

DownloadState steamState(const steam::Download& download) {
    if (download.active && !download.paused) {
        const bool moving =
            download.updateState.empty() ||
            std::ranges::find(transferStates, download.updateState) != transferStates.end();
        return moving ? DownloadState::Downloading : DownloadState::Installing;
    }
    if (download.paused || download.queueIndex < 0) {
        return DownloadState::Paused;
    }
    return DownloadState::Queued;
}

void setTransfer(DownloadRow& row, const library::Transfer& transfer) {
    row.bytesDone = transfer.done;
    row.bytesTotal = transfer.total;
    row.bytesPerSecond = transfer.perSecond;
    row.secondsLeft = transfer.secondsLeft;
}

constexpr int endedGroup = 4;

/// Where a row sorts: what moves now, then what waits on the player, then the queue, then the
/// updates on offer, then what ended.
int group(DownloadState state) {
    switch (state) {
    case DownloadState::Downloading:
    case DownloadState::Installing:
    case DownloadState::Uninstalling:
        return 0;
    case DownloadState::Paused:
        return 1;
    case DownloadState::Queued:
        return 2;
    case DownloadState::Finished:
    case DownloadState::Failed:
    case DownloadState::Cancelled:
    case DownloadState::Uninstalled:
        break;
    }
    return endedGroup;
}

} // namespace

std::string emulatorDownloadKey(const std::string& id) {
    return "emulator:" + id;
}

std::string elsewhereKey(const std::string& id) {
    return "on:" + id;
}

bool ended(DownloadState state) noexcept {
    return state == DownloadState::Finished || state == DownloadState::Failed ||
           state == DownloadState::Cancelled || state == DownloadState::Uninstalled;
}

namespace {

/// What the row's owner lets the player do with the download itself.
std::vector<DownloadAction> ownerActions(const DownloadRow& row) {
    // An uninstall stopped half way leaves half a game, so it has no Cancel; a romset list is
    // fetched for the library, not on the player's request.
    // A copy past its transfer is being checked or taken over by its store.
    if (ended(row.state) || row.state == DownloadState::Uninstalling ||
        row.kind == DownloadKind::RomsetList ||
        (row.kind == DownloadKind::LanCopy && row.state == DownloadState::Installing)) {
        return {};
    }
    if (row.waiting) {
        return {DownloadAction::Remove};
    }
    if (row.held) {
        return {DownloadAction::Resume, DownloadAction::Cancel};
    }
    if (row.store != library::Source::Steam || !row.inSteamQueue) {
        // An install openSU runs (Steam's before its download is queued) or an emulator
        // download.
        if (row.pausable && row.state == DownloadState::Downloading) {
            return {DownloadAction::Pause, DownloadAction::Cancel};
        }
        return {DownloadAction::Cancel};
    }
    switch (row.state) {
    case DownloadState::Downloading:
    case DownloadState::Installing:
        return {DownloadAction::Pause};
    case DownloadState::Paused:
        if (row.queueIndex == 0) {
            return {DownloadAction::Resume, DownloadAction::Remove};
        }
        return {DownloadAction::MoveToTop, DownloadAction::Remove};
    case DownloadState::Queued: {
        std::vector<DownloadAction> actions{DownloadAction::MoveToTop};
        // Place 1 moves up by going to the top; the head itself is the active download.
        if (row.queueIndex >= 2) {
            actions.push_back(DownloadAction::MoveUp);
        }
        if (!row.lastInQueue) {
            actions.push_back(DownloadAction::MoveDown);
        }
        actions.push_back(DownloadAction::Remove);
        return actions;
    }
    case DownloadState::Finished:
    case DownloadState::Failed:
    case DownloadState::Cancelled:
    case DownloadState::Uninstalling:
    case DownloadState::Uninstalled:
        break;
    }
    return {};
}

} // namespace

std::optional<int> percentOf(const DownloadRow& row) {
    constexpr double percentScale = 100.0;
    if (!row.fraction) {
        return std::nullopt;
    }
    return static_cast<int>(std::floor(std::clamp(*row.fraction, 0.0, 1.0) * percentScale));
}

std::vector<DownloadAction> actionsFor(const DownloadRow& row) {
    std::vector<DownloadAction> actions = ownerActions(row);
    if (row.kind == DownloadKind::Game && row.inLibrary) {
        actions.push_back(DownloadAction::OpenGame);
    }
    return actions;
}

std::string_view label(DownloadAction action) noexcept {
    switch (action) {
    case DownloadAction::Pause:
        return "Pause";
    case DownloadAction::Resume:
        return "Resume";
    case DownloadAction::MoveToTop:
        return "Download now";
    case DownloadAction::MoveUp:
        return "Move up";
    case DownloadAction::MoveDown:
        return "Move down";
    case DownloadAction::Remove:
        return "Remove";
    case DownloadAction::Cancel:
        return "Cancel";
    case DownloadAction::OpenGame:
        return "Game page";
    }
    return "";
}

std::string_view label(DownloadState state) noexcept {
    switch (state) {
    case DownloadState::Queued:
        return "Queued";
    case DownloadState::Downloading:
        return "Downloading";
    case DownloadState::Paused:
        return "Paused";
    case DownloadState::Installing:
        return "Installing";
    case DownloadState::Finished:
        return "Finished";
    case DownloadState::Failed:
        return "Failed";
    case DownloadState::Cancelled:
        return "Cancelled";
    case DownloadState::Uninstalling:
        return "Uninstalling";
    case DownloadState::Uninstalled:
        return "Uninstalled";
    }
    return "";
}

std::string_view spelling(DownloadState state) noexcept {
    switch (state) {
    case DownloadState::Queued:
        return "queued";
    case DownloadState::Downloading:
        return "downloading";
    case DownloadState::Paused:
        return "paused";
    case DownloadState::Installing:
        return "installing";
    case DownloadState::Finished:
        return "finished";
    case DownloadState::Failed:
        return "failed";
    case DownloadState::Cancelled:
        return "cancelled";
    case DownloadState::Uninstalling:
        return "uninstalling";
    case DownloadState::Uninstalled:
        return "uninstalled";
    }
    return "";
}

const DownloadRow* DownloadsBoard::find(std::string_view key) const {
    const auto found = std::ranges::find(rows_, key, &DownloadRow::key);
    return found == rows_.end() ? nullptr : &*found;
}

namespace {

bool underWay(const DownloadRow& row) {
    return row.state == DownloadState::Queued || row.state == DownloadState::Downloading ||
           row.state == DownloadState::Paused || row.state == DownloadState::Installing;
}

} // namespace

bool DownloadsBoard::installing(std::string_view id) const {
    const DownloadRow* row = find(id);
    return row != nullptr && !row->update && !row->verify && underWay(*row);
}

bool DownloadsBoard::updating(std::string_view id) const {
    const DownloadRow* row = find(id);
    return row != nullptr && row->update && underWay(*row);
}

std::optional<std::string> DownloadsBoard::progress(std::string_view key) const {
    const DownloadRow* row = find(key);
    if (row == nullptr || !underWay(*row)) {
        return std::nullopt;
    }
    return figure(key);
}

std::string DownloadsBoard::amounts(std::string_view key) const {
    const DownloadRow* row = find(key);
    if (row == nullptr || !underWay(*row)) {
        return {};
    }
    std::string text = ui::transferText(
        {.done = row->bytesDone, .total = row->bytesTotal, .secondsLeft = row->secondsLeft});
    if (row->kind == DownloadKind::Game && !text.empty() && !row->from.empty()) {
        text += "  ·  from " + row->from;
    }
    return text;
}

std::string DownloadsBoard::figure(std::string_view key) const {
    const DownloadRow* row = find(key);
    if (row == nullptr) {
        return {};
    }
    if (row->waiting) {
        return std::string{label(DownloadState::Queued)};
    }
    if (row->state == DownloadState::Paused) {
        return std::string{label(DownloadState::Paused)};
    }
    const std::optional<int> percent = percentOf(*row);
    return percent ? std::to_string(*percent) + "%" : std::string{};
}

bool DownloadsBoard::verifying(std::string_view id) const {
    const DownloadRow* row = find(id);
    return row != nullptr && row->verify && underWay(*row);
}

DownloadsBoard::GameJobs DownloadsBoard::gameJobs() const {
    GameJobs jobs;
    for (const DownloadRow& row : rows_) {
        if (row.kind == DownloadKind::Game && underWay(row)) {
            jobs.emplace(row.key, GameJob{.update = row.update,
                                          .verify = row.verify,
                                          .figure = figure(row.key),
                                          .amounts = amounts(row.key),
                                          .percent = percentOf(row).value_or(0)});
        }
    }
    return jobs;
}

void DownloadsBoard::removed(const std::string& key) {
    entries_.erase(key);
    removed_.insert(key);
    order();
}

void DownloadsBoard::clearEnded() {
    for (auto& [key, at] : entries_) {
        if (ended(at.row.state)) {
            at.clearedEnd = at.endedAt + 1;
        }
    }
    order();
}

bool DownloadsBoard::anyEnded() const {
    return std::ranges::any_of(rows_, [](const DownloadRow& row) {
        return ended(row.state);
    });
}

DownloadsBoard::Entry& DownloadsBoard::entry(const std::string& key) {
    const auto [at, made] = entries_.try_emplace(key);
    if (made) {
        at->second.row.key = key;
        at->second.seen = tick_;
    }
    return at->second;
}

void DownloadsBoard::update(const Sources& sources) {
    ++tick_;
    // The queues are read whole each update: a job taken off or started leaves its waiting row.
    std::erase_if(entries_, [](const auto& item) {
        return item.second.row.waiting || item.second.row.held;
    });
    std::set<std::string> live;
    if (sources.install) {
        applyInstall(*sources.install, live);
    }
    if (sources.steamReady) {
        applySteam(sources.steam, live);
    }
    applyDownload(sources.emulator, sources.emulatorEnded, emulatorDownloadKey, live);
    applyDownload(sources.runner, sources.runnerEnded, runnerKey, live);
    applyRomsetLists(sources.romsetLists, live);
    applyCopies(sources.copies, live);
    applyWaiting(sources, live);
    applyPaused(sources.installsPaused, live);
    settle(live, sources.steamReady);
    markLibraryGames();
    measure(sources.now);
    order();
}

void DownloadsBoard::measure(std::chrono::steady_clock::time_point now) {
    constexpr std::chrono::seconds window{2};
    for (auto& [key, at] : entries_) {
        DownloadRow& row = at.row;
        if (row.state != DownloadState::Downloading || row.bytesTotal == 0 || row.bytesPerSecond) {
            at.pace.reset();
            continue;
        }
        if (!at.pace || row.bytesDone < at.pace->bytes) {
            at.pace = Pace{.since = now, .bytes = row.bytesDone, .perSecond = {}};
        }
        Pace& pace = *at.pace;
        if (const std::chrono::duration<double> passed = now - pace.since; passed >= window) {
            const double measured =
                static_cast<double>(row.bytesDone - pace.bytes) / passed.count();
            pace.perSecond = pace.perSecond ? std::midpoint(*pace.perSecond, measured) : measured;
            pace.since = now;
            pace.bytes = row.bytesDone;
        }
        if (pace.perSecond) {
            row.bytesPerSecond = static_cast<std::uint64_t>(*pace.perSecond);
            row.secondsLeft = library::secondsLeftAt(
                {.done = row.bytesDone, .total = row.bytesTotal, .perSecond = row.bytesPerSecond});
        }
    }
}

void DownloadsBoard::markLibraryGames() {
    for (auto& [key, at] : entries_) {
        DownloadRow& row = at.row;
        row.inLibrary =
            row.kind == DownloadKind::Game && row.store && !titles_(*row.store, row.id).empty();
    }
}

void DownloadsBoard::applyInstall(const Installs::Status& install, std::set<std::string>& live) {
    const InstallJob::Status& job = install.job;
    const bool removing = install.work == Installs::Work::Uninstall;
    const std::string key = keyOf(install.store, job.appId);
    const bool running = job.phase == Phase::Running || job.phase == Phase::Licence;
    if (job.phase == Phase::Paused) {
        return;
    }

    if (!running) {
        const auto found = entries_.find(key);
        if (found != entries_.end() && found->second.endSerial == job.serial) {
            return;
        }
    }
    Entry& at = entry(key);
    DownloadRow& row = at.row;
    row.store = install.store;
    row.kind = DownloadKind::Game;
    row.id = job.appId;
    row.title = job.title;
    row.fraction = job.fraction;
    row.update = install.work == Installs::Work::Update;
    row.verify = install.work == Installs::Work::Verify;
    row.detail = job.phase == Phase::Failed ? job.failure : job.line;
    row.pausable = install.pausable;
    setTransfer(row, job.transfer);
    row.from = job.from;
    row.inSteamQueue = false;
    row.queueIndex = -1;
    switch (job.phase) {
    case Phase::Running:
    case Phase::Licence:
        if (removing) {
            row.state = DownloadState::Uninstalling;
            row.fraction.reset();
        } else {
            row.state = job.fraction ? DownloadState::Downloading : DownloadState::Queued;
        }
        at.live = true;
        live.insert(key);
        return;
    case Phase::Done:
        row.state = removing ? DownloadState::Uninstalled : DownloadState::Finished;
        row.fraction = removing ? std::nullopt : std::optional{1.0};
        break;
    case Phase::Failed:
        row.state = DownloadState::Failed;
        break;
    case Phase::Cancelled:
    case Phase::Paused:
        row.state = DownloadState::Cancelled;
        break;
    }
    at.live = false;
    at.endSerial = job.serial;
    at.endedAt = tick_;
}

std::string DownloadsBoard::steamTitle(const steam::Download& download) const {
    // The library's title first, so the row reads as the game's tile does.
    if (std::string title = titles_(library::Source::Steam, download.appId); !title.empty()) {
        return title;
    }
    if (!download.name.empty()) {
        return download.name;
    }
    return "Steam app " + download.appId;
}

void DownloadsBoard::applySteam(const std::vector<steam::Download>& queue,
                                std::set<std::string>& live) {
    int last = -1;
    for (const steam::Download& download : queue) {
        last = std::max(last, download.queueIndex);
    }
    std::set<std::string, std::less<>> listed;
    for (const steam::Download& download : queue) {
        const std::string key = keyOf(library::Source::Steam, download.appId);
        listed.insert(key);
        if (removed_.contains(key)) {
            continue;
        }
        Entry& at = entry(key);
        DownloadRow& row = at.row;
        if (row.state == DownloadState::Failed && !download.active && download.queueIndex < 0) {
            // Steam still lists what it dropped; the row keeps saying why.
            continue;
        }
        row.store = library::Source::Steam;
        row.kind = download.tool ? DownloadKind::Tool : DownloadKind::Game;
        row.id = download.appId;
        row.title = steamTitle(download);
        row.state = steamState(download);
        row.update = download.active && !download.installing;
        row.fraction = download.progress;
        row.bytesDone = download.bytesDone;
        row.bytesTotal = download.bytesTotal;
        row.bytesPerSecond = download.bytesPerSecond;
        row.secondsLeft = download.secondsLeft;
        row.detail.clear();
        row.inSteamQueue = true;
        row.queueIndex = download.queueIndex;
        row.lastInQueue = download.queueIndex >= last;
        at.live = true;
        live.insert(key);
    }
    // A removal is over once Steam no longer lists it.
    std::erase_if(removed_, [&listed](const std::string& key) {
        return !listed.contains(key);
    });
}

void DownloadsBoard::applyDownload(const std::optional<EmulatorLook>& running,
                                   const std::optional<EmulatorEnd>& end,
                                   const std::function<std::string(const std::string&)>& key,
                                   std::set<std::string>& live) {
    if (running) {
        Entry& at = entry(key(running->id));
        DownloadRow& row = at.row;
        row.kind = running->kind;
        row.id = running->id;
        row.title = running->name;
        setTransfer(row, {.done = running->received, .total = running->total});
        row.fraction = running->total > 0 ? std::optional{static_cast<double>(running->received) /
                                                          static_cast<double>(running->total)}
                                          : std::nullopt;
        row.state = running->total > 0 && running->received >= running->total
                        ? DownloadState::Installing
                    : running->paused ? DownloadState::Paused
                                      : DownloadState::Downloading;
        row.held = row.state == DownloadState::Paused;
        row.pausable = true;
        row.detail.clear();
        at.live = true;
        live.insert(row.key);
    }
    if (!end || live.contains(key(end->id))) {
        return;
    }
    const auto found = entries_.find(key(end->id));
    if (found != entries_.end() && found->second.endSerial == end->serial) {
        return;
    }
    Entry& at = entry(key(end->id));
    at.row.kind = end->kind;
    at.row.id = end->id;
    at.row.title = end->name;
    at.row.state = end->state;
    at.row.held = false;
    at.row.detail = end->text;
    if (end->state == DownloadState::Finished) {
        at.row.fraction = 1.0;
    }
    at.live = false;
    at.endSerial = end->serial;
    at.endedAt = tick_;
}

void DownloadsBoard::applyRomsetLists(const std::vector<RomsetListLook>& lists,
                                      std::set<std::string>& live) {
    for (std::size_t place = 0; place < lists.size(); ++place) {
        const RomsetListLook& list = lists[place];
        Entry& at = entry(romsetListKey(list.id));
        DownloadRow& row = at.row;
        const bool wasLive = at.live || at.endedAt == 0;
        row.kind = DownloadKind::RomsetList;
        row.id = list.id;
        row.title = "Romset list · " + list.name;
        setTransfer(row, {.done = list.received, .total = list.total});
        row.fraction = list.total > 0 ? std::optional{static_cast<double>(list.received) /
                                                      static_cast<double>(list.total)}
                                      : std::nullopt;
        row.state = list.state == DownloadState::Downloading && list.total > 0 &&
                            list.received >= list.total
                        ? DownloadState::Installing
                        : list.state;
        row.detail = list.detail;
        // The lists wait in the order they are fetched in.
        row.queueIndex = static_cast<int>(place);
        at.live = !ended(row.state);
        if (at.live) {
            live.insert(row.key);
        } else if (wasLive) {
            at.endedAt = tick_;
        }
    }
}

void DownloadsBoard::applyCopies(const std::vector<CopyLook>& copies, std::set<std::string>& live) {
    std::set<std::string, std::less<>> listed;
    for (const CopyLook& copy : copies) {
        Entry& at = entry(copyKey(copy));
        listed.insert(at.row.key);
        DownloadRow& row = at.row;
        const bool wasLive = at.live || at.endedAt == 0;
        row.kind = copy.kind;
        row.id = copy.id;
        row.title = copy.title;
        row.from = copy.from;
        row.state = copy.state;
        row.bytesDone = copy.done;
        row.bytesTotal = copy.total;
        row.fraction =
            copy.total > 0
                ? std::optional{static_cast<double>(copy.done) / static_cast<double>(copy.total)}
                : copy.fraction;
        row.bytesPerSecond = copy.bytesPerSecond;
        row.secondsLeft = copy.secondsLeft;
        row.detail = copy.detail;
        at.live = !ended(row.state);
        if (at.live) {
            live.insert(row.key);
        } else if (wasLive) {
            at.endedAt = tick_;
        }
    }
    for (auto& [key, at] : entries_) {
        if (fromLook(at.row.kind) && at.live && !listed.contains(key)) {
            at.live = false;
            at.row.state = DownloadState::Cancelled;
            at.endedAt = tick_;
        }
    }
}

void DownloadsBoard::applyWaiting(const Sources& sources, std::set<std::string>& live) {
    int place = 0;
    const auto wait = [this, &live, &place](const std::string& key) -> DownloadRow& {
        Entry& at = entry(key);
        at.live = true;
        live.insert(key);
        DownloadRow& row = at.row;
        row.state = DownloadState::Queued;
        row.waiting = true;
        row.fraction.reset();
        row.detail.clear();
        row.inSteamQueue = false;
        // Its place in openSU's queue orders it among the queued rows.
        row.queueIndex = place++;
        return row;
    };
    for (const Installs::Waiting& job : sources.installsWaiting) {
        DownloadRow& row = wait(keyOf(job.store, job.id));
        row.store = job.store;
        row.kind = DownloadKind::Game;
        row.id = job.id;
        row.title = job.title;
        row.update = job.work == Installs::Work::Update;
        row.verify = job.work == Installs::Work::Verify;
    }
    for (const WaitingLook& download : sources.emulatorsWaiting) {
        DownloadRow& row = wait(emulatorDownloadKey(download.id));
        row.kind = download.kind;
        row.id = download.id;
        row.title = download.name;
    }
}

void DownloadsBoard::applyPaused(const std::vector<Installs::Paused>& jobs,
                                 std::set<std::string>& live) {
    for (const Installs::Paused& paused : jobs) {
        const std::string key = keyOf(paused.job.store, paused.job.id);
        Entry& at = entry(key);
        at.live = true;
        live.insert(key);
        at.row = DownloadRow{.key = key,
                             .store = paused.job.store,
                             .id = paused.job.id,
                             .title = paused.job.title,
                             .state = DownloadState::Paused,
                             .update = paused.job.work == Installs::Work::Update,
                             .fraction = paused.status.fraction,
                             .bytesDone = paused.status.transfer.done,
                             .bytesTotal = paused.status.transfer.total,
                             .held = true};
    }
}

void DownloadsBoard::settle(const std::set<std::string>& live, bool steamReady) {
    for (auto it = entries_.begin(); it != entries_.end();) {
        Entry& at = it->second;
        if (!at.live || live.contains(it->first) || !at.row.inSteamQueue) {
            ++it;
            continue;
        }
        if (!steamReady) {
            // Steam cannot be asked: nothing is known of its downloads.
            it = entries_.erase(it);
            continue;
        }
        // Steam took it off its queue: done.
        at.live = false;
        at.row.state = DownloadState::Finished;
        at.row.fraction = 1.0;
        at.row.bytesPerSecond.reset();
        at.row.secondsLeft.reset();
        at.endedAt = tick_;
        ++it;
    }
}

void DownloadsBoard::order() {
    std::vector<const Entry*> sorted;
    sorted.reserve(entries_.size());
    for (const auto& [key, at] : entries_) {
        if (ended(at.row.state) && at.clearedEnd == at.endedAt + 1) {
            continue;
        }
        sorted.push_back(&at);
    }
    const auto rank = [](const Entry* at) {
        const int place = group(at->row.state);
        // Ended rows: the latest first.
        const std::uint64_t when =
            place == endedGroup ? ~at->endedAt : static_cast<std::uint64_t>(at->row.queueIndex + 1);
        return std::tuple{place, when, at->seen, std::string_view{at->row.key}};
    };
    std::ranges::sort(sorted, [&rank](const Entry* a, const Entry* b) {
        return rank(a) < rank(b);
    });
    rows_.clear();
    for (const Entry* at : sorted) {
        rows_.push_back(at->row);
    }
}

} // namespace opensu::app
