// player_profiles — the shell's profiles: the book in this run's files, opened before anything
// reads saves, the saves from before profiles moved into the first profile's as it opens
// (`profiles::moveIntoProfile`), and what the save owners are told of the profile a game plays as:
// its id and the runner's folder for it.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

#include "observe/observable.hpp"
#include "player_files.hpp"
#include "profiles/profile_book.hpp"

namespace opensu::app {

class PlayerProfiles {
  public:
    /// Opens the book in `files` and moves the saves under `runnerSaves` (`Config::savesDir`) and
    /// `files`' state dir that predate profiles; throws `std::runtime_error` when the book cannot
    /// be kept.
    PlayerProfiles(const PlayerFiles& files, std::filesystem::path runnerSaves);

    [[nodiscard]] profiles::ProfileBook& book() noexcept {
        return book_;
    }
    [[nodiscard]] const profiles::ProfileBook& book() const noexcept {
        return book_;
    }
    /// Why the saves from before profiles could not all be moved; empty when they were.
    [[nodiscard]] const std::string& moveProblem() const noexcept {
        return moveProblem_;
    }
    /// The profile `id` here is the player `theirs` is on `peer` (`ProfileBook::become`): its saves
    /// and their backups go with it to that id. False with `error` when it cannot be, everything as
    /// it was. No game may be running.
    [[nodiscard]] bool become(const std::string& id, const std::string& theirs,
                              const std::string& peer, std::string& error);
    /// The runner's saves root, which each profile's folder is under.
    [[nodiscard]] const std::filesystem::path& runnerSaves() const noexcept {
        return runnerSaves_;
    }

    /// The profiles and the one played as, to watch. The book changes on any thread, so a change
    /// is told at the next `service`.
    [[nodiscard]] const observe::Observable<profiles::ProfileBook::Kept>&
    observed() const noexcept {
        return kept_;
    }
    /// Once per main loop iteration.
    void service();

  private:
    profiles::ProfileBook book_;
    std::filesystem::path runnerSaves_;
    std::filesystem::path stateDir_;
    std::string moveProblem_;
    /// The book's `changes` that `kept_` has.
    std::uint64_t seen_;
    observe::Observable<profiles::ProfileBook::Kept> kept_;
};

} // namespace opensu::app
