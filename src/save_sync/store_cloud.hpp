// store_cloud — the saves of one store's games in that store's cloud, before a game starts and
// after it ends, with the shared rule and conflict pick. The store (`CloudStore`) finds the folders
// and moves the files; this keeps the record (per game the content hash of the save folders and the
// mark of the cloud's saves when they last synced), decides which side is newer by it, and keeps a
// copy of what is replaced under `<backups>/save-backups/<store>/<game>/`: the save folders in
// `<UTC time>/` each time the cloud's replace them, and the cloud's saves in `cloud/<UTC time>/`
// the first time saves from here replace them and whenever those there never were here. Without
// that copy nothing is replaced. Work runs on a thread of its own.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "library/game.hpp"
#include "save_sync.hpp"

namespace opensu::save_sync {

/// The saves a store's cloud holds of a game.
struct CloudSaveSet {
    /// Changes whenever they do; empty when it holds none.
    std::string mark;
    /// When they were made, in Unix time, and their size; 0 when the store does not say.
    std::int64_t modified{0};
    std::uint64_t bytes{0};
};

/// A folder a game keeps saves in here.
struct SaveFolder {
    /// The store's name for it, where a game has several; empty for the only one.
    std::string name;
    std::filesystem::path folder;
};

/// How a game's saves stand here and in the cloud.
struct CloudLook {
    std::vector<SaveFolder> folders;
    CloudSaveSet cloud;
};

/// One store's cloud. Called on `StoreCloud`'s thread; a failure is `error`, in words for the
/// player.
class CloudStore {
  public:
    CloudStore() = default;
    virtual ~CloudStore() = default;
    CloudStore(const CloudStore&) = delete;
    CloudStore& operator=(const CloudStore&) = delete;
    CloudStore(CloudStore&&) = delete;
    CloudStore& operator=(CloudStore&&) = delete;

    /// "epic", in paths and as the target's id, and "Epic".
    [[nodiscard]] virtual std::string_view id() const = 0;
    [[nodiscard]] virtual std::string_view name() const = 0;
    /// Whether `game` is an installed game of this store with cloud saves.
    [[nodiscard]] virtual bool serves(const library::Game& game) const = 0;

    [[nodiscard]] virtual std::optional<CloudLook>
    look(const std::stop_token& stop, const library::Game& game, std::string& error) = 0;
    /// Puts the cloud's saves in the folders; what the cloud holds now.
    [[nodiscard]] virtual std::optional<CloudSaveSet> take(const std::stop_token& stop,
                                                           const library::Game& game,
                                                           const CloudLook& seen,
                                                           std::string& error) = 0;
    /// Whether what saves from here replace stays in the cloud, so that no copy is made of it.
    [[nodiscard]] virtual bool keepsReplaced() const {
        return false;
    }
    /// Puts the cloud's saves in `into`, each named folder's in one of its name; false when it
    /// cannot. The game's own folders and the cloud are left alone.
    [[nodiscard]] virtual bool copy(const std::stop_token& stop, const library::Game& game,
                                    const CloudLook& seen, const std::filesystem::path& into,
                                    std::string& error) = 0;
    /// Puts the folders' saves in the cloud; what the cloud holds now. Fails when the cloud no
    /// longer holds what was `seen`.
    [[nodiscard]] virtual std::optional<CloudSaveSet> give(const std::stop_token& stop,
                                                           const library::Game& game,
                                                           const CloudLook& seen,
                                                           std::string& error) = 0;
};

class StoreCloud {
  public:
    struct Setup {
        std::unique_ptr<CloudStore> store;
        std::filesystem::path recordFile;
        /// The state dir, under whose `save-backups` save folders are backed up.
        std::filesystem::path backups;
        /// What `standing` gives changed; called on its thread.
        std::function<void()> changed;
    };

    explicit StoreCloud(Setup setup);
    ~StoreCloud();
    StoreCloud(const StoreCloud&) = delete;
    StoreCloud& operator=(const StoreCloud&) = delete;
    StoreCloud(StoreCloud&&) = delete;
    StoreCloud& operator=(StoreCloud&&) = delete;

    [[nodiscard]] bool serves(const library::Game& game) const;

    /// Syncs before `game` starts; `prepared` says when that is done.
    [[nodiscard]] std::uint64_t prepare(const library::Game& game);
    [[nodiscard]] bool prepared(std::uint64_t ticket) const;
    /// Syncs after it ended, and from "Sync now".
    void sync(const library::Game& game);
    /// Finds how its saves stand; nothing is moved.
    void look(const library::Game& game);
    /// The player's pick in a conflict: the cloud's (`theirs`) or these.
    void keep(const library::Game& game, bool theirs);
    /// How its saves stood when last asked, the store as the target; nothing before that.
    [[nodiscard]] std::optional<TargetSaves> standing(const std::string& gameId) const;
    [[nodiscard]] bool busy(const std::string& gameId) const;

  private:
    enum class Pick : std::uint8_t { None, Ours, Theirs };
    struct Job {
        library::Game game;
        Pick pick{Pick::None};
        bool lookOnly{false};
        std::uint64_t ticket{0};
    };
    struct Synced {
        std::string hash;
        std::string mark;
        /// The mark of the cloud's saves last copied before saves from here replaced them; empty
        /// before the first time.
        std::string copied;
    };

    void queue(Job job);
    void work(const std::stop_token& stop);
    [[nodiscard]] TargetSaves run(const std::stop_token& stop, const Job& job);
    /// `folders` copied to a new backup folder; false, with `error`, when they cannot be.
    [[nodiscard]] bool backedUp(const library::Game& game, const std::vector<SaveFolder>& folders,
                                std::string& error) const;
    /// The cloud's saves copied to a new backup folder; false, with `error`, when they cannot be.
    [[nodiscard]] bool cloudCopied(const std::stop_token& stop, const library::Game& game,
                                   const CloudLook& seen, std::string& error) const;
    /// Where `game`'s backups go.
    [[nodiscard]] std::filesystem::path backupsOf(const library::Game& game) const;
    /// Writes the record; under `mutex_`.
    void keep() const;

    Setup setup_;
    mutable std::mutex mutex_;
    std::map<std::string, Synced, std::less<>> record_;
    std::map<std::string, TargetSaves, std::less<>> standings_;
    std::deque<Job> jobs_;
    std::set<std::string, std::less<>> running_;
    std::uint64_t issued_{0};
    std::set<std::uint64_t> finished_;
    std::condition_variable_any wake_;
    /// Last, so it stops before what it uses goes.
    std::jthread worker_;
};

} // namespace opensu::save_sync
