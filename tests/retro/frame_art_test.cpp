// Where a frame's transparent hole is, which the picture then fills.
#include "frame_art.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <vector>

#include "support/test_main.hpp"

namespace {

using namespace opensu;

void expect(bool condition, const char* what) {
    if (!condition) {
        throw std::runtime_error{what};
    }
}

constexpr unsigned width = 16;
constexpr unsigned height = 9;

/// An opaque image whose pixels in x 3 to 12 and y 1 to 7 are clear.
std::vector<std::uint8_t> framed() {
    std::vector<std::uint8_t> rgba(std::size_t{width} * height * 4, 255);
    for (std::size_t y = 1; y <= 7; ++y) {
        for (std::size_t x = 3; x <= 12; ++x) {
            rgba[(y * width + x) * 4 + 3] = 0;
        }
    }
    return rgba;
}

void theHoleIsFound() {
    settings::FrameArt art;
    expect(retro::takeHole(framed(), width, height, art) && art.x == 3 && art.y == 1 &&
               art.width == 10 && art.height == 7,
           "the picture goes where the frame is clear");
    const std::vector<std::uint8_t> solid(std::size_t{width} * height * 4, 255);
    expect(!retro::takeHole(solid, width, height, art), "a solid image has no place for it");
    const std::vector<std::uint8_t> clear(std::size_t{width} * height * 4, 0);
    expect(retro::takeHole(clear, width, height, art) && art.width == width && art.height == height,
           "a clear one is all picture");
}

} // namespace

int main() try {
    theHoleIsFound();
    std::printf("frame art: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
