// loop_cost — what the shell's loop costs: user instructions retired per pass on the loop's thread
// (its CPU time where no counter opens), the whole pass and its present, logged as run-end lines
// when the stretch it counts ends: a game starting or ending, or openSU closing.
#pragma once

#include <cstdint>
#include <string>

#include "lucent/count_histogram.h"
#include "lucent/thread_work_counter.h"

namespace opensu::app {

class LoopCost {
  public:
    /// Counts on the calling thread; `stretch` names what the loop is doing (`in game, on the
    /// stage`).
    explicit LoopCost(std::string stretch);
    /// Logs the run-end lines.
    ~LoopCost();
    LoopCost(const LoopCost&) = delete;
    LoopCost& operator=(const LoopCost&) = delete;
    LoopCost(LoopCost&&) = delete;
    LoopCost& operator=(LoopCost&&) = delete;

    /// The pass's present begins.
    void presentBegins();
    /// The pass's present ended; `drawn` when it drew a frame.
    void presentEnds(bool drawn);
    /// A pass of the loop ended, on the thread that made this.
    void pass();

  private:
    /// The run-end lines' names, made up front so the destructor builds no string.
    std::string loopName_;
    std::string presentName_;
    std::string stretch_;
    lucent::perf::ThreadWorkCounter counter_;
    std::uint64_t last_;
    std::uint64_t presentFrom_{0};
    std::uint64_t present_{0};
    std::uint64_t drawn_{0};
    lucent::perf::CountHistogram work_;
    lucent::perf::CountHistogram presents_;
};

} // namespace opensu::app
