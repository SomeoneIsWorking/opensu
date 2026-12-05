#include "night_light.hpp"

namespace paintedwall::app {

bool nightLightSupported() {
    return false;
}

std::unique_ptr<DesktopNight> openDesktopNight(const std::filesystem::path& /*xdgConfigHome*/) {
    return nullptr;
}

std::unique_ptr<NightLightOutput> openNightLightOutput(bool /*loginSession*/,
                                                       bool /*insideGamescope*/,
                                                       const std::string& /*waylandDisplay*/) {
    return nullptr;
}

} // namespace paintedwall::app
