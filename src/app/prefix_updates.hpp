// prefix_updates — Wine prefixes brought up to date for a new Wine or Proton build before a game
// needs them: each one another build set up last (`library::wine::prefixUpdates`) has its shared
// session joined and left on a thread, as a game would, so the build updates it then. A game
// started meanwhile joins the same session. Waits while a game runs or a runner downloads; each
// prefix is tried once per build and run. A prefix taken over from Lutris first gets Lutris's files
// in place of its links to them (`library::lutris::replaceLinks`), once a run. Never in a hidden
// run or without the display games show on.
#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <set>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "launch/shared_sessions.hpp"
#include "library/wine.hpp"

namespace opensu::app {

class PrefixUpdates {
  public:
    /// The prefixes Lutris had, and its data folder.
    struct FromLutris {
        std::filesystem::path data;
        std::vector<std::filesystem::path> prefixes;
    };
    struct Hooks {
        /// The prefixes to update now.
        std::function<std::vector<library::wine::PrefixUpdate>()> outdated;
        /// The prefixes that may link into Lutris's folder; none once that is gone.
        std::function<FromLutris()> fromLutris;
        /// Whether a game runs, whose session an update could meet under another build, or a
        /// runner is being checked, downloaded or tested.
        std::function<bool()> busy;
        /// What a game's session is told of the pads (`gamepad::PadSource::gameEnvironment`).
        std::function<std::vector<std::string>()> padEnvironment;
    };

    /// `sessions` outlives this; `allowed` is false in a hidden run and without a display.
    PrefixUpdates(launch::SharedSessions& sessions, bool allowed, Hooks hooks)
        : sessions_{sessions}, allowed_{allowed}, hooks_{std::move(hooks)} {
    }

    /// The library or the runners changed: looks for prefixes at the next `service` not busy.
    void look() noexcept {
        due_ = true;
    }
    /// Starts the updates due. Main loop only.
    void service();
    /// Whether an update runs now.
    [[nodiscard]] bool running() const noexcept {
        return running_;
    }

  private:
    void update(const library::wine::PrefixUpdate& outdated, const std::stop_token& stop);

    /// Puts Lutris's files in place of the prefixes' links to them.
    static void keepFiles(const FromLutris& lutris);

    launch::SharedSessions& sessions_;
    bool allowed_;
    Hooks hooks_;
    bool due_{false};
    /// The prefix and the Proton build of each update started in this run.
    std::set<std::pair<std::string, std::string>> tried_;
    /// The prefixes whose links into Lutris's folder were looked at in this run.
    std::set<std::filesystem::path> madeWhole_;
    std::atomic<bool> running_{false};
    /// Last, so it stops before what it uses goes.
    std::jthread worker_;
};

} // namespace opensu::app
