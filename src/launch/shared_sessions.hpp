// shared_sessions — the processes games of one place share (`library::SharedSession`, a Wine
// prefix's wineserver and services), held in a group of their own beside the games' groups: the
// first game there starts them, the last one out ends them. Stopping one game's group then never
// reaches what the others need. A session starting or ending holds up only its own place.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <list>
#include <mutex>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

#include "containment.hpp"
#include "display/game_display.hpp"
#include "library/game.hpp"
#include "process_launcher.hpp"

namespace opensu::launch {

class SharedSessions {
  public:
    /// `session` names the groups (`<session>-shared-N.scope`); `outputDir` holds their output
    /// where the launcher keeps none; `display` is where the games show,
    /// which the shared processes must use too.
    SharedSessions(std::string session, Containment containment, std::filesystem::path outputDir,
                   display::GameDisplaySource display);
    SharedSessions(const SharedSessions&) = delete;
    SharedSessions& operator=(const SharedSessions&) = delete;
    /// Ends every session still held.
    ~SharedSessions();

    /// A game of `shared`'s place starts: the first one runs `start` in a new group and waits for
    /// it to exit 0, one that comes meanwhile waits for the same start. Another `ready` than the
    /// session's own is refused: its processes are another Wine's. So is a game that needs
    /// something run there `once` while others hold the place. False with `failure` when
    /// it cannot, or once `stop` is requested, which ends a start this call runs; the caller then
    /// holds nothing. Any thread.
    [[nodiscard]] bool join(const library::SharedSession& shared, std::string& failure,
                            const std::stop_token& stop = {});
    /// A game that joined `shared` is over: the last one out runs `stop`, then stops the group.
    /// Any thread.
    void leave(const library::SharedSession& shared);

  private:
    enum class State : std::uint8_t { Starting, Up, Failed, Ending };
    struct Session {
        Session(Containment containment, library::SharedSession place)
            : shared{std::move(place)}, group{containment} {
        }
        const library::SharedSession shared;
        /// Under `mutex_`, as `games` and `failure`.
        State state{State::Starting};
        /// The games holding it, those waiting for its start among them.
        unsigned games{1};
        std::string failure;
        ProcessLauncher group;
    };
    using Held = std::list<Session>::iterator;

    /// The session of `key` a game can hold, starting or up; the end when there is none. Under
    /// `mutex_`.
    [[nodiscard]] Held usable(const std::string& key);
    /// Whether `key`'s last session is still being ended. Under `mutex_`.
    [[nodiscard]] bool leaving(const std::string& key) const;
    /// Waits for a start of `key` to end and its games to go; false when they stay, or on `stop`.
    [[nodiscard]] bool awaitIdle(std::unique_lock<std::mutex>& lock, const std::string& key,
                                 const std::stop_token& stop);
    /// Runs what a game of `shared` needs once there on `display`, its output logged, until it ends
    /// or `stop`.
    static void runOnce(const library::SharedSession& shared, const display::GameDisplay& display,
                        const std::stop_token& stop);
    /// Runs `session`'s start as the group `name`; false with `failure`, the group ended.
    [[nodiscard]] bool start(Session& session, const std::string& name, std::string& failure,
                             const std::stop_token& stop) const;
    /// One game fewer waits for the failed `held`, which goes with the last. Under `mutex_`.
    void drop(Held held);
    /// Runs `session`'s stop and stops its group.
    static void end(Session& session);

    std::string session_;
    Containment containment_;
    std::filesystem::path outputDir_;
    display::GameDisplaySource display_;
    std::mutex mutex_;
    /// A session's state changed, or one is gone.
    std::condition_variable_any changed_;
    /// Stable addresses: a start and an end run on their session without `mutex_`.
    std::list<Session> sessions_;
    unsigned made_{0};
};

} // namespace opensu::launch
