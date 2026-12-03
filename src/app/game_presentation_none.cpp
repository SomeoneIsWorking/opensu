#include "game_presentation.hpp"

namespace paintedwall::app {

bool presentationOnPlatform() noexcept {
    return false;
}

std::unique_ptr<PresentationOutput> openPresentationOutput(bool /*insideGamescope*/,
                                                           const std::string& /*x11Display*/) {
    return nullptr;
}

} // namespace paintedwall::app
