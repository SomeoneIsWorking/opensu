#include "loop_cost.hpp"

#include <utility>

#include "lucent/log.h"

namespace opensu::app {

LoopCost::LoopCost(std::string stretch) : stretch_{std::move(stretch)}, last_{counter_.read()} {
}

LoopCost::~LoopCost() {
    const bool instructions = counter_.unit() == lucent::perf::WorkUnit::instructions;
    const char* unit = instructions ? "insn" : "cpu-ns";
    lucent::info("perf", "shell loop run-end: {} passes, {} drawn, {}, {}", work_.count(), drawn_,
                 stretch_,
                 instructions ? "user instructions retired"
                              : "thread CPU time ns (fallback: no instruction counter opens here)");
    lucent::perf::log_line("shell loop " + stretch_, work_, unit, "pass");
    lucent::perf::log_line("shell present " + stretch_, presents_, unit, "pass");
}

void LoopCost::presentBegins() {
    presentFrom_ = counter_.read();
}

void LoopCost::presentEnds(bool drawn) {
    present_ = counter_.read() - presentFrom_;
    if (drawn) {
        ++drawn_;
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
