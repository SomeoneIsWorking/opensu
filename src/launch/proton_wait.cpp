#include "proton_wait.hpp"

#include <algorithm>
#include <array>

#include "lucent/text.h"

namespace opensu::launch {
namespace {

constexpr std::array<std::string_view, 2> waiters{"umu.exe", "steam.exe"};

bool isWindowsProgram(std::string_view program) {
    return lucent::text::ascii_lower(program).ends_with(".exe");
}

} // namespace

bool isProtonWaiter(std::string_view program) {
    return std::ranges::find(waiters, lucent::text::ascii_lower(program)) != waiters.end();
}

bool ProtonWait::ended(std::span<const std::string> programs, Clock::time_point now) {
    const bool waits = std::ranges::any_of(programs, isProtonWaiter);
    const bool plays = std::ranges::any_of(programs, [](const std::string& program) {
        return isWindowsProgram(program) && !isProtonWaiter(program);
    });
    seen_ = seen_ || plays;
    if (!seen_ || plays || !waits) {
        aloneSince_.reset();
        return false;
    }
    aloneSince_ = aloneSince_.value_or(now);
    return now - *aloneSince_ >= grace;
}

} // namespace opensu::launch
