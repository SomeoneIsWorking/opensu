#include "activity_call.hpp"
#include "adult_games.hpp"
#include "lucent/log.h"

namespace opensu::library {

AdultGames adultGames() {
    const android::ActivityCall call;
    if (!call.ready()) {
        return AdultGames::LeftOut;
    }
    const bool shown =
        call.env()->CallBooleanMethod(call.activity(), call.method("showsAdultGames", "()Z")) != 0;
    if (const std::string thrown = call.takeException(); !thrown.empty()) {
        lucent::warn("library", "whether adult games may show cannot be read: {}", thrown);
        return AdultGames::LeftOut;
    }
    return shown ? AdultGames::Shown : AdultGames::LeftOut;
}

} // namespace opensu::library
