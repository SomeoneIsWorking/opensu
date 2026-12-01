#include "frame_generation.hpp"

namespace paintedwall::retro {

std::unique_ptr<FrameGeneration>
FrameGeneration::open(const settings::FrameGenSettings& /*settings*/,
                      const std::filesystem::path& /*losslessDll*/, bool /*measuring*/,
                      std::string& why) {
    why = "frame generation is not built here";
    return nullptr;
}

} // namespace paintedwall::retro
