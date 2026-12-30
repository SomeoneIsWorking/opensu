// session_join — a game started beside the session it shares: joins the session on a thread of its
// own and tells the game's program in a file once it may use it (`SharedSession::gate`).
#pragma once

#include <filesystem>
#include <future>
#include <stop_token>
#include <string>

#include "library/game.hpp"
#include "shared_sessions.hpp"

namespace opensu::launch {

class SessionJoin {
  public:
    /// Makes the file at `gate` the program waits on; false when it cannot be made.
    [[nodiscard]] bool open(std::filesystem::path gate);
    /// Joins `place` in `sessions`; both outlive this until `end`.
    void begin(SharedSessions& sessions, const library::SharedSession& place);
    /// Whether the join is still under way.
    [[nodiscard]] bool pending() const;
    /// Why the join failed by itself, waiting for it only once it has; empty when it has not.
    [[nodiscard]] std::string failure() const;
    /// Gives up a start still under way. Any thread.
    void giveUp();
    /// The game is over: gives up a join under way, leaves the session it joined and removes the
    /// file.
    void end();

  private:
    std::filesystem::path gate_;
    std::stop_source stop_;
    /// The join's failure, empty once the session is up.
    std::shared_future<std::string> joined_;
    SharedSessions* sessions_{nullptr};
    const library::SharedSession* place_{nullptr};
};

} // namespace opensu::launch
