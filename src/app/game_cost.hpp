// game_cost — what the shell's own loop costs while a game runs: user instructions retired per
// pass on the loop's thread (its CPU time where no counter opens), logged as run-end lines when
// the game ends, saying where the game showed (docs/plans/painted-wall-hosts-game-view.md).
#pragma once

#include <cstdint>
#include <string>

#include "lucent/count_histogram.h"
#include "lucent/thread_work_counter.h"

namespace paintedwall::app {

class GameCost {
  public:
    /// Counts on the calling thread; `where` names where the game shows (`on the stage`).
    explicit GameCost(std::string where);
    /// Logs the run-end lines.
    ~GameCost();
    GameCost(const GameCost&) = delete;
    GameCost& operator=(const GameCost&) = delete;
    GameCost(GameCost&&) = delete;
    GameCost& operator=(GameCost&&) = delete;

    /// A pass of the loop ended, on the thread that made this.
    void pass();

  private:
    std::string where_;
    lucent::perf::ThreadWorkCounter counter_;
    std::uint64_t last_;
    lucent::perf::CountHistogram work_;
};

} // namespace paintedwall::app
