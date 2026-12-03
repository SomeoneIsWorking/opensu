#include "game_cost.hpp"

#include <utility>

#include "lucent/log.h"

namespace paintedwall::app {

GameCost::GameCost(std::string where) : where_{std::move(where)}, last_{counter_.read()} {
}

GameCost::~GameCost() {
    const bool instructions = counter_.unit() == lucent::perf::WorkUnit::instructions;
    lucent::info("perf", "shell in game run-end: {} passes, the game {}, {}", work_.count(), where_,
                 instructions ? "user instructions retired"
                              : "thread CPU time ns (fallback: no instruction counter opens here)");
    lucent::perf::log_line("shell loop in game", work_, instructions ? "insn" : "cpu-ns", "pass");
}

void GameCost::pass() {
    const std::uint64_t now = counter_.read();
    work_.add(now - last_);
    last_ = now;
}

} // namespace paintedwall::app
