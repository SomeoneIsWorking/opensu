#include <algorithm>

#include "video_codec.hpp"

namespace opensu::stream {
namespace {

constexpr int half = 1 << 15;
/// 1.0 in the 16.16 fixed point the chroma terms are kept in.
constexpr int fixedScale = 65536;
constexpr float fixedOne = static_cast<float>(fixedScale);
/// Chroma's zero, as a sample in [0, 1].
constexpr float chromaZero = 128.0F / 255.0F;

std::uint8_t clamped(int value) {
    return static_cast<std::uint8_t>(std::clamp(value, 0, 255));
}

} // namespace

void rgbaFromYcbcr(const YcbcrPlanes& planes, std::vector<std::uint8_t>& rgba) {
    const auto columns = static_cast<std::size_t>(planes.width);
    const auto rows = static_cast<std::size_t>(planes.height);
    const std::size_t step = planes.chromaStep;
    rgba.resize(columns * rows * 4);
    // Each pixel's chroma terms, worked out once for the two rows that share them; the pass over a
    // row is then one straight loop the compiler vectorises.
    std::vector<int> redParts(columns);
    std::vector<int> greenParts(columns);
    std::vector<int> blueParts(columns);
    for (std::size_t y = 0; y < rows; ++y) {
        if (y % 2 == 0) {
            const std::size_t chromaRow = (y / 2) * planes.chromaStride;
            const std::uint8_t* blue = planes.blue.data() + chromaRow;
            const std::uint8_t* red = planes.red.data() + chromaRow;
            for (std::size_t x = 0; x < columns; ++x) {
                const int cb = blue[(x / 2) * step] - 128;
                const int cr = red[(x / 2) * step] - 128;
                redParts[x] = bt709.redFromCr * cr + half;
                greenParts[x] = half - bt709.greenFromCb * cb - bt709.greenFromCr * cr;
                blueParts[x] = bt709.blueFromCb * cb + half;
            }
        }
        const std::uint8_t* luma = planes.luma.data() + y * planes.lumaStride;
        std::uint8_t* out = rgba.data() + y * columns * 4;
        for (std::size_t x = 0; x < columns; ++x) {
            const int lumaValue = luma[x] * fixedScale;
            // A negative sum's quotient rounds toward zero, which clamps to 0 as its floor would.
            out[x * 4] = clamped((lumaValue + redParts[x]) / fixedScale);
            out[x * 4 + 1] = clamped((lumaValue + greenParts[x]) / fixedScale);
            out[x * 4 + 2] = clamped((lumaValue + blueParts[x]) / fixedScale);
            out[x * 4 + 3] = 255;
        }
    }
}

gpu2d::YcbcrToRgb rgbFromBt709() noexcept {
    const float red = static_cast<float>(bt709.redFromCr) / fixedOne;
    const float greenCb = static_cast<float>(bt709.greenFromCb) / fixedOne;
    const float greenCr = static_cast<float>(bt709.greenFromCr) / fixedOne;
    const float blue = static_cast<float>(bt709.blueFromCb) / fixedOne;
    return gpu2d::YcbcrToRgb{.red = {1.0F, 0.0F, red, -red * chromaZero},
                             .green = {1.0F, -greenCb, -greenCr, (greenCb + greenCr) * chromaZero},
                             .blue = {1.0F, blue, 0.0F, -blue * chromaZero}};
}

} // namespace opensu::stream
