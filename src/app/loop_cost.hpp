// loop_cost — what the shell's loop costs: user instructions retired per pass on the loop's thread
// (its CPU time where no counter opens), the whole pass and its present, logged as run-end lines
// when the stretch it counts ends: a game starting or ending, or openSU closing.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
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
    /// Why a frame is drawn.
    enum class Why : std::uint8_t {
        /// The shell's own picture changed.
        Shell,
        /// Only the game's next picture is due.
        Picture,
        /// Neither: a resting loop's minute, a splash, or a frame the control channel asked for.
        Other,
    };
    /// The pass's present ended; `drawn` why it drew a frame, nothing when it drew none.
    void presentEnds(std::optional<Why> drawn);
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
    /// Frames drawn, by `Why`.
    std::array<std::uint64_t, 3> drawn_{};
    lucent::perf::CountHistogram work_;
    lucent::perf::CountHistogram presents_;
};

} // namespace opensu::app
