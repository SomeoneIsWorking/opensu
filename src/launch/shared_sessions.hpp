// shared_sessions — the processes games of one place share (`library::SharedSession`, a Wine
// prefix's wineserver and services), held in a group of their own beside the games' groups: the
// first game there starts them, the last one out ends them. Stopping one game's group then never
// reaches what the others need.
#pragma once

#include <filesystem>
#include <list>
#include <mutex>
#include <string>
#include <vector>

#include "containment.hpp"
#include "library/game.hpp"
#include "process_launcher.hpp"

namespace opensu::launch {

class SharedSessions {
  public:
    /// `session` names the groups (`<session>-shared-N.scope`); `outputDir` holds their output
    /// where the launcher keeps none; `displayEnvironment` is the display the games show on,
    /// which the shared processes must use too.
    SharedSessions(std::string session, Containment containment, std::filesystem::path outputDir,
                   std::vector<std::string> displayEnvironment);
    SharedSessions(const SharedSessions&) = delete;
    SharedSessions& operator=(const SharedSessions&) = delete;
    /// Ends every session still held.
    ~SharedSessions();

    /// A game of `shared`'s place starts: the first one runs `start` in a new group, with the
    /// game's `environment` (Wine's device service reads the pads by it), and waits for it to exit
    /// 0. False with `failure` when it cannot; nothing is then held. Any thread.
    [[nodiscard]] bool join(const library::SharedSession& shared,
                            const std::vector<std::string>& environment, std::string& failure);
    /// A game that joined `shared` is over: the last one out runs `stop`, then stops the group.
    /// Any thread.
    void leave(const library::SharedSession& shared);

  private:
    struct Session {
        explicit Session(Containment containment) : group{containment} {
        }
        library::SharedSession shared;
        unsigned games{0};
        ProcessLauncher group;
    };

    /// Runs `session`'s stop and stops its group. Under `mutex_`.
    static void end(Session& session);

    std::string session_;
    Containment containment_;
    std::filesystem::path outputDir_;
    std::vector<std::string> displayEnvironment_;
    std::mutex mutex_;
    std::list<Session> sessions_;
    unsigned made_{0};
};

} // namespace opensu::launch
