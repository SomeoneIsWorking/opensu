#include "screen_off.hpp"

namespace opensu::app {

std::unique_ptr<ScreenPower> openScreenPower(bool /*loginSession*/, bool /*insideGamescope*/,
                                             const std::string& /*waylandDisplay*/) {
    return nullptr;
}

} // namespace opensu::app
