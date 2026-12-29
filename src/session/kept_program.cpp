#include "kept_program.hpp"

#include <utility>

#include "lucent/log.h"

namespace opensu::session {
namespace {

/// How often its end is looked for.
constexpr std::chrono::seconds lookEvery{1};

} // namespace

KeptProgram::KeptProgram(Options options)
    : options_{std::move(options)}, process_{options_.containment} {
}

bool KeptProgram::start() {
    std::string failure;
    if (!process_.start(options_.group, options_.program.string(), options_.arguments, failure,
                        options_.environment, {}, options_.output)) {
        lucent::warn("files", "{} did not start: {}", options_.name, failure);
        return false;
    }
    lucent::info("files", "{} runs: {}", options_.name, options_.program.string());
    return true;
}

void KeptProgram::service(Clock::time_point now) {
    if (over_ || (looked_ && now - *looked_ < lookEvery)) {
        return;
    }
    const bool first = !looked_;
    looked_ = now;
    if (!first && process_.startedRunning()) {
        return;
    }
    if (!first && !budget_.spend(now)) {
        lucent::warn("files", "{} keeps ending; it is not started again", options_.name);
        over_ = true;
        return;
    }
    if (!first) {
        // What it left behind goes before its group is used again.
        process_.stop();
    }
    over_ = !start();
}

} // namespace opensu::session
