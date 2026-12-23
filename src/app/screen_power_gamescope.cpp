#include <stdexcept>

#include "lucent/log.h"
#include "screen_off.hpp"
#include "session/display_sleep.hpp"

namespace opensu::app {
namespace {

class GamescopeScreens final : public ScreenPower {
  public:
    explicit GamescopeScreens(const std::string& display)
        : screens_{display::GameDisplaySource::fixed(
              {.x11Display = {}, .waylandDisplay = display, .eiSocket = {}})} {
    }

    bool set(bool on) override {
        return screens_.set(!on);
    }

  private:
    session::DisplaySleep screens_;
};

} // namespace

std::unique_ptr<ScreenPower> openScreenPower(bool loginSession, bool insideGamescope,
                                             const std::string& waylandDisplay) {
    if (!loginSession || !insideGamescope) {
        return nullptr;
    }
    try {
        return std::make_unique<GamescopeScreens>(waylandDisplay);
    } catch (const std::runtime_error& refused) {
        lucent::warn("screen", "the screen cannot be turned off: {}", refused.what());
        return nullptr;
    }
}

} // namespace opensu::app
