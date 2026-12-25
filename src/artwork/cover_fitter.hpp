// cover_fitter — covers that do not fit their tile: on a worker, each game's cover is decoded for
// its size, and one of another shape than the tile's (it would be cropped or letterboxed) gets
// another of the tile's shape, kept as its fitted cover (`CoverOverrides`): for a wide tile its
// store's own wide cover, which needs no key, else SteamGridDB's first, with the player's key. A
// game with no art and none coming (`ArtworkStore::coverless`: an own game, a ROM libretro has no
// thumbnail for) gets one the same way by its title. A game with a chosen cover is left alone.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <set>
#include <stop_token>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include "artwork_fetcher.hpp"
#include "artwork_store.hpp"
#include "cover_overrides.hpp"
#include "library/game.hpp"
#include "net/web_client.hpp"
#include "steamgriddb.hpp"

namespace opensu::artwork {

/// A game's fitted cover, now on disk.
struct FittedCover {
    std::string id;
    std::filesystem::path cover;
};

class CoverFitter {
  public:
    /// `store` says which games have no art and none coming; `sources` is where the stores are.
    CoverFitter(const CoverOverrides& overrides, const SteamGridDb& steamGridDb,
                const ArtworkStore& store, RemoteSources sources);
    ~CoverFitter();
    CoverFitter(const CoverFitter&) = delete;
    CoverFitter& operator=(const CoverFitter&) = delete;

    /// Replaces the queue with the games whose cover may not fit a tile of `shape`.
    void request(const std::vector<library::Game>& games, CoverShape shape);
    /// Adds one game, whose cover just arrived or whose source just came back without one.
    void check(const library::Game& game, CoverShape shape);

    /// The covers fitted since the last call.
    [[nodiscard]] std::vector<FittedCover> take();
    /// Whether nothing is queued or being fitted.
    [[nodiscard]] bool idle() const;
    /// The games with no art of their own queued or being fitted, whose tiles wait for a cover.
    [[nodiscard]] std::vector<std::string> pendingGames() const;

  private:
    struct Work {
        library::Game game;
        CoverShape shape{CoverShape::Square};
        /// SteamGridDB did not answer for it once already this round.
        bool retried{false};
    };

    [[nodiscard]] bool wanted(const library::Game& game, CoverShape shape) const;
    void run(const std::stop_token& stop);
    /// What the worker does after one game.
    enum class Outcome : std::uint8_t {
        Next,
        /// SteamGridDB did not answer: a pause, and the game once more at the end of the round.
        Retry,
        /// No key, a refused key, a cover that cannot be kept or the fitter stopping: the round
        /// ends.
        Stop,
    };

    /// Whether a store may have a cover of `shape` for `game`.
    [[nodiscard]] static bool storeMayHave(const library::Game& game, CoverShape shape);
    /// Fits one game with its store's wide cover: what to do next, or nothing when it has none.
    std::optional<Outcome> fitFromStore(const Work& work, const std::stop_token& stop);
    /// Keeps `bytes` as the game's fitted cover and tells of it.
    Outcome keep(const Work& work, const std::string& bytes);
    /// Fits one game; a requested `stop` abandons its requests and keeps nothing of it.
    Outcome fit(const Work& work, const std::stop_token& stop);

    const CoverOverrides& overrides_;
    const SteamGridDb& steamGridDb_;
    const ArtworkStore& store_;
    const RemoteSources sources_;
    net::WebClient web_;
    /// The covers already seen to fit, with their file and shape. Worker only.
    std::set<std::tuple<std::string, std::filesystem::path, CoverShape>> fits_;
    /// The lookups whose store had no wide cover since openSU started. Worker only.
    std::set<std::string> storeless_;

    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    std::vector<Work> queue_;
    std::vector<FittedCover> done_;
    bool busy_{false};
    /// The game being fitted, while `busy_`.
    library::Game fitting_;
    /// Last, so the worker stops before anything it reads is destroyed.
    std::jthread worker_;
};

} // namespace opensu::artwork
