#include "game_end.hpp"

#include <string>

namespace opensu::app {

EndNotice noticeOf(const GameEnd& end) {
    if (!end.closedFor.empty()) {
        return {end.title + " was closed: " + end.closedFor, true};
    }
    if (!end.runnerError.empty()) {
        return {end.runnerError, true};
    }
    if (const std::string crash = end.exitStatus ? crashName(*end.exitStatus) : std::string{};
        !crash.empty()) {
        return {end.title + " crashed (" + crash + ")", true};
    }
    if (end.cancelled) {
        return {end.title + " launch cancelled", false};
    }
    if (!end.failure.empty()) {
        return {end.failure, true};
    }
    return {end.title + " closed", false};
}

} // namespace opensu::app
