#include "loop_cost.hpp"

#include <numeric>
#include <utility>

#include "lucent/log.h"

namespace opensu::app {

LoopCost::LoopCost(std::string stretch)
    : loopName_{"shell loop " + stretch}, presentName_{"shell present " + stretch},
      stretch_{std::move(stretch)}, last_{counter_.read()} {
}

LoopCost::~LoopCost() {
    const bool instructions = counter_.unit() == lucent::perf::WorkUnit::instructions;
    const char* unit = instructions ? "insn" : "cpu-ns";
    lucent::info("perf", "shell loop run-end: {} passes, {} drawn, {}, {}", work_.count(),
                 std::accumulate(drawn_.begin(), drawn_.end(), std::uint64_t{0}), stretch_,
                 instructions ? "user instructions retired"
                              : "thread CPU time ns (fallback: no instruction counter opens here)");
    lucent::info("perf",
                 "shell draws {}: {} for the shell's own change, {} for a picture alone, {} else",
                 stretch_, drawn_[0], drawn_[1], drawn_[2]);
    lucent::perf::log_line(loopName_, work_, unit, "pass");
    lucent::perf::log_line(presentName_, presents_, unit, "pass");
}

void LoopCost::presentBegins() {
    presentFrom_ = counter_.read();
}

void LoopCost::presentEnds(std::optional<Why> drawn) {
    present_ = counter_.read() - presentFrom_;
    if (drawn) {
        ++drawn_.at(static_cast<std::size_t>(*drawn));
    }
}

void LoopCost::pass() {
    const std::uint64_t now = counter_.read();
    work_.add(now - last_);
    presents_.add(present_);
    present_ = 0;
    last_ = now;
}

} // namespace opensu::app
