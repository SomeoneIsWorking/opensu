#include "store_cloud.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "json_text.hpp"
#include "library/save_copy.hpp"
#include "lucent/log.h"
#include "save_bundle.hpp"

namespace opensu::save_sync {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;
using Standing = TargetSaves::Standing;

/// The cloud's mark in the record; Epic's is its newest manifest's name.
constexpr const char* markField = "manifest";
constexpr const char* copiedField = "cloudCopied";
/// The folder of the cloud's saves among a game's backups.
constexpr const char* cloudFolder = "cloud";

/// The files in `folders` as shared bundles count them: their content hash, bytes and newest
/// time; no hash when they hold none, and nothing, with `error`, when one cannot be read.
std::optional<SaveStatus> statusOf(const std::vector<SaveFolder>& folders, std::string& error) {
    SaveBundle all;
    for (const SaveFolder& each : folders) {
        std::error_code ec;
        if (!fs::is_directory(each.folder, ec)) {
            continue;
        }
        library::saves::EmulatorSaves saves;
        saves.emulatorName = "the game";
        saves.slots.push_back(
            library::saves::SaveSlot{.kind = library::saves::SlotKind::Account,
                                     .user = {},
                                     .current = true,
                                     .root = each.folder,
                                     .content = {each.folder},
                                     .format = library::saves::SaveFormat::AsIs,
                                     .bytes = 0,
                                     .modified = std::chrono::system_clock::now()});
        std::optional<SaveBundle> bundle = bundleOf(saves, error);
        if (!bundle) {
            return std::nullopt;
        }
        for (BundleFile& file : bundle->files) {
            file.path = each.name.empty() ? file.path : each.name + "/" + file.path;
            all.files.push_back(std::move(file));
        }
    }
    if (all.files.empty()) {
        return SaveStatus{};
    }
    const auto newest = all.modified().value_or(std::chrono::system_clock::time_point{});
    return SaveStatus{
        .counter = 0,
        .hash = all.hash(),
        .bytes = all.bytes(),
        .modified = std::chrono::floor<std::chrono::seconds>(newest).time_since_epoch().count()};
}

SaveStatus statusOf(const CloudSaveSet& cloud) {
    return SaveStatus{
        .counter = 0, .hash = cloud.mark, .bytes = cloud.bytes, .modified = cloud.modified};
}

} // namespace

StoreCloud::StoreCloud(Setup setup) : setup_{std::move(setup)} {
    std::error_code ec;
    if (fs::is_regular_file(setup_.recordFile, ec)) {
        std::ifstream in{setup_.recordFile};
        const json document = json::parse(in, nullptr, false);
        if (document.is_object()) {
            for (const auto& [game, entry] : document.items()) {
                if (entry.is_object()) {
                    record_.insert_or_assign(game, Synced{.hash = textField(entry, "hash"),
                                                          .mark = textField(entry, markField),
                                                          .copied = textField(entry, copiedField)});
                }
            }
        }
    }
    worker_ = std::jthread{[this](const std::stop_token& stop) {
        work(stop);
    }};
}

StoreCloud::~StoreCloud() {
    worker_.request_stop();
    wake_.notify_all();
}

bool StoreCloud::serves(const library::Game& game) const {
    return setup_.store->serves(game);
}

std::uint64_t StoreCloud::prepare(const library::Game& game) {
    std::uint64_t ticket = 0;
    {
        const std::lock_guard lock{mutex_};
        ticket = ++issued_;
    }
    queue(Job{.game = game, .pick = Pick::None, .lookOnly = false, .ticket = ticket});
    return ticket;
}

bool StoreCloud::prepared(std::uint64_t ticket) const {
    const std::lock_guard lock{mutex_};
    return finished_.contains(ticket);
}

void StoreCloud::sync(const library::Game& game) {
    queue(Job{.game = game, .pick = Pick::None, .lookOnly = false, .ticket = 0});
}

void StoreCloud::look(const library::Game& game) {
    queue(Job{.game = game, .pick = Pick::None, .lookOnly = true, .ticket = 0});
}

void StoreCloud::keep(const library::Game& game, bool theirs) {
    queue(Job{
        .game = game, .pick = theirs ? Pick::Theirs : Pick::Ours, .lookOnly = false, .ticket = 0});
}

std::optional<TargetSaves> StoreCloud::standing(const std::string& gameId) const {
    const std::lock_guard lock{mutex_};
    const auto found = standings_.find(gameId);
    return found == standings_.end() ? std::nullopt : std::optional{found->second};
}

bool StoreCloud::busy(const std::string& gameId) const {
    const std::lock_guard lock{mutex_};
    return running_.contains(gameId) || std::ranges::any_of(jobs_, [&gameId](const Job& job) {
               return job.game.id == gameId && !job.lookOnly;
           });
}

void StoreCloud::queue(Job job) {
    if (!serves(job.game)) {
        if (job.ticket != 0) {
            const std::lock_guard lock{mutex_};
            finished_.insert(job.ticket);
        }
        return;
    }
    {
        const std::lock_guard lock{mutex_};
        jobs_.push_back(std::move(job));
    }
    wake_.notify_all();
}

void StoreCloud::work(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        Job job;
        {
            std::unique_lock lock{mutex_};
            if (!wake_.wait(lock, stop, [this] {
                    return !jobs_.empty();
                })) {
                return;
            }
            job = std::move(jobs_.front());
            jobs_.pop_front();
            running_.insert(job.game.id);
        }
        TargetSaves standing = run(stop, job);
        {
            const std::lock_guard lock{mutex_};
            standings_.insert_or_assign(job.game.id, std::move(standing));
            running_.erase(job.game.id);
            if (job.ticket != 0) {
                finished_.insert(job.ticket);
            }
        }
        setup_.changed();
    }
}

fs::path StoreCloud::backupsOf(const library::Game& game) const {
    return setup_.backups / library::saves::backupsFolder / std::string{setup_.store->id()} /
           game.sourceId;
}

bool StoreCloud::cloudCopied(const std::stop_token& stop, const library::Game& game,
                             const CloudLook& seen, std::string& error) const {
    const fs::path copy = library::saves::newBackupFolder(backupsOf(game) / cloudFolder,
                                                          std::chrono::system_clock::now());
    std::error_code ec;
    fs::create_directories(copy, ec);
    if (ec || !setup_.store->copy(stop, game, seen, copy, error)) {
        error = "what the cloud holds cannot be copied first: " + (ec ? ec.message() : error);
        std::error_code left;
        fs::remove_all(copy, left);
        return false;
    }
    lucent::info("saves", "{}: the cloud's saves copied to {}", game.title, copy.string());
    return true;
}

bool StoreCloud::backedUp(const library::Game& game, const std::vector<SaveFolder>& folders,
                          std::string& error) const {
    const fs::path backup =
        library::saves::newBackupFolder(backupsOf(game), std::chrono::system_clock::now());
    std::error_code ec;
    for (const SaveFolder& each : folders) {
        std::error_code missing;
        if (ec || !fs::is_directory(each.folder, missing)) {
            continue;
        }
        const fs::path into = each.name.empty() ? backup : backup / each.name;
        fs::create_directories(into, ec);
        if (!ec) {
            fs::copy(each.folder, into, fs::copy_options::recursive, ec);
        }
    }
    if (ec) {
        error = "the save folder cannot be backed up: " + ec.message();
        return false;
    }
    lucent::info("saves", "{}: the save folder backed up in {}", game.title, backup.string());
    return true;
}

TargetSaves StoreCloud::run(const std::stop_token& stop, const Job& job) {
    CloudStore& store = *setup_.store;
    TargetSaves standing{.targetId = std::string{store.id()},
                         .targetName = std::string{store.name()},
                         .standing = Standing::Failed,
                         .ours = {},
                         .theirs = std::nullopt,
                         .problem = {}};
    std::string error;
    const std::optional<CloudLook> seen = store.look(stop, job.game, error);
    std::optional<SaveStatus> ours = seen ? statusOf(seen->folders, error) : std::nullopt;
    if (!ours) {
        standing.problem = error;
        lucent::warn("saves", "{}: {}'s cloud cannot be asked: {}", job.game.title, store.name(),
                     error);
        return standing;
    }
    const std::string& mark = seen->cloud.mark;
    standing.ours = *ours;
    standing.theirs = statusOf(seen->cloud);
    Synced last;
    {
        const std::lock_guard lock{mutex_};
        if (const auto found = record_.find(job.game.id); found != record_.end()) {
            last = found->second;
        }
    }
    SyncState sync = SyncState::InSync;
    if (ours->hash.empty() != mark.empty()) {
        sync = ours->hash.empty() ? SyncState::Pull : SyncState::Push;
    } else if (!ours->hash.empty()) {
        sync = stateOf(ours->hash != last.hash, mark != last.mark);
    }
    if (job.pick == Pick::Theirs && !mark.empty()) {
        sync = SyncState::Pull;
    } else if (job.pick == Pick::Ours && !ours->hash.empty()) {
        sync = SyncState::Push;
    }
    const auto record = [this, &job, &last](const std::string& hash, const std::string& cloudMark) {
        const std::lock_guard lock{mutex_};
        record_.insert_or_assign(job.game.id,
                                 Synced{.hash = hash, .mark = cloudMark, .copied = last.copied});
        keep();
    };
    switch (sync) {
    case SyncState::InSync:
        record(ours->hash, mark);
        standing.standing = Standing::InSync;
        return standing;
    case SyncState::Conflict:
        standing.standing = Standing::Conflict;
        return standing;
    case SyncState::Pull:
        standing.standing = Standing::NewerThere;
        break;
    case SyncState::Push:
        standing.standing = Standing::NewerHere;
        break;
    }
    if (job.lookOnly) {
        return standing;
    }
    const bool pull = sync == SyncState::Pull;
    std::optional<CloudSaveSet> now;
    if (!pull) {
        bool safe = mark.empty() || store.keepsReplaced() || mark == last.copied ||
                    (!last.copied.empty() && mark == last.mark);
        if (!safe && cloudCopied(stop, job.game, *seen, error)) {
            safe = true;
            last.copied = mark;
            // Kept at once: a giving that fails is tried again without another copy.
            record(last.hash, last.mark);
        }
        if (safe) {
            now = store.give(stop, job.game, *seen, error);
        }
    } else if (ours->hash.empty() || backedUp(job.game, seen->folders, error)) {
        now = store.take(stop, job.game, *seen, error);
    }
    ours = now ? statusOf(seen->folders, error) : std::nullopt;
    if (!ours) {
        standing.standing = Standing::Failed;
        standing.problem = error;
        lucent::warn("saves", "{}: {}'s cloud saves cannot be {}: {}", job.game.title, store.name(),
                     pull ? "taken" : "given", error);
        return standing;
    }
    standing.ours = *ours;
    standing.theirs = statusOf(*now);
    record(ours->hash, now->mark);
    lucent::info("saves", "{}: {} {}'s cloud", job.game.title,
                 pull ? "took the saves from" : "gave the saves to", store.name());
    standing.standing = Standing::InSync;
    return standing;
}

void StoreCloud::keep() const {
    json document = json::object();
    for (const auto& [game, synced] : record_) {
        document[game] = {
            {"hash", synced.hash}, {markField, synced.mark}, {copiedField, synced.copied}};
    }
    std::string error;
    if (!fileio::writeWhole(setup_.recordFile, document.dump(2) + "\n", error)) {
        lucent::warn("saves", "the record of {}'s cloud saves cannot be kept: {}",
                     setup_.store->name(), error);
    }
}

} // namespace opensu::save_sync
