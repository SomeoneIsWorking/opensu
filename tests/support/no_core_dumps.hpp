// no_core_dumps — for a test whose processes crash on purpose.
#pragma once

#include <sys/resource.h>

namespace opensu::test {

/// No crash of this process or its children starts the system's crash handler. One byte, not zero:
/// Linux still runs a handler that core_pattern pipes to at zero, and skips it at one.
inline void leaveNoCoreDumps() noexcept {
    const rlimit limit{1, 1};
    static_cast<void>(::setrlimit(RLIMIT_CORE, &limit));
}

} // namespace opensu::test
