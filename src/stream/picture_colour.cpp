#include <algorithm>

#include "video_codec.hpp"

namespace opensu::stream {
namespace {

constexpr int half = 1 << 15;
/// 1.0 in the 16.16 fixed point the conversion is kept in.
constexpr int fixedScale = 65536;
constexpr float fixedOne = static_cast<float>(fixedScale);
/// Chroma's zero, as a sample in [0, 1].
constexpr float chromaZero = 128.0F / 255.0F;

/// RGB from samples in 16.16 fixed point: luma less `lumaZero` times `luma`, plus each chroma
/// sample less 128 times its factors.
struct Conversion {
    int lumaZero{0};
    int luma{0};
    int redFromCr{0};
    int greenFromCb{0};
    int greenFromCr{0};
    int blueFromCb{0};
};

/// `value`, which is not negative, rounded to fixed point.
constexpr int fixed(double value) {
    const double scaled = value * fixedScale;
    const int whole = static_cast<int>(scaled);
    return scaled - whole < 0.5 ? whole : whole + 1;
}

constexpr Conversion conversionOf(YcbcrCoding coding) {
    const bool bt709 = coding.matrix == YcbcrMatrix::Bt709;
    // Red's, blue's and green's shares of luma.
    const double red = bt709 ? 0.2126 : 0.299;
    const double blue = bt709 ? 0.0722 : 0.114;
    const double green = 1.0 - red - blue;
    const double chroma = coding.fullRange ? 1.0 : 255.0 / 224.0;
    const double fromCr = 2.0 * (1.0 - red) * chroma;
    const double fromCb = 2.0 * (1.0 - blue) * chroma;
    return Conversion{.lumaZero = coding.fullRange ? 0 : 16,
                      .luma = coding.fullRange ? fixedScale : fixed(255.0 / 219.0),
                      .redFromCr = fixed(fromCr),
                      .greenFromCb = fixed(fromCb * blue / green),
                      .greenFromCr = fixed(fromCr * red / green),
                      .blueFromCb = fixed(fromCb)};
}

std::uint8_t clamped(int value) {
    return static_cast<std::uint8_t>(std::clamp(value, 0, 255));
}

/// `planes` in `coding`, a constant so that a full range's luma costs a shift.
template <YcbcrCoding coding>
void convert(const YcbcrPlanes& planes, std::vector<std::uint8_t>& rgba) {
    constexpr Conversion by = conversionOf(coding);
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
                redParts[x] = by.redFromCr * cr + half;
                greenParts[x] = half - by.greenFromCb * cb - by.greenFromCr * cr;
                blueParts[x] = by.blueFromCb * cb + half;
            }
        }
        const std::uint8_t* luma = planes.luma.data() + y * planes.lumaStride;
        std::uint8_t* out = rgba.data() + y * columns * 4;
        for (std::size_t x = 0; x < columns; ++x) {
            const int lumaValue = (luma[x] - by.lumaZero) * by.luma;
            // A negative sum's quotient rounds toward zero, which clamps to 0 as its floor would.
            out[x * 4] = clamped((lumaValue + redParts[x]) / fixedScale);
            out[x * 4 + 1] = clamped((lumaValue + greenParts[x]) / fixedScale);
            out[x * 4 + 2] = clamped((lumaValue + blueParts[x]) / fixedScale);
            out[x * 4 + 3] = 255;
        }
    }
}

} // namespace

void rgbaFromYcbcr(const YcbcrPlanes& planes, std::vector<std::uint8_t>& rgba) {
    constexpr YcbcrCoding bt709Video{.matrix = YcbcrMatrix::Bt709, .fullRange = false};
    constexpr YcbcrCoding bt601Full{.matrix = YcbcrMatrix::Bt601, .fullRange = true};
    constexpr YcbcrCoding bt601Video{.matrix = YcbcrMatrix::Bt601, .fullRange = false};
    if (planes.coding == bt709Video) {
        convert<bt709Video>(planes, rgba);
    } else if (planes.coding == bt601Full) {
        convert<bt601Full>(planes, rgba);
    } else if (planes.coding == bt601Video) {
        convert<bt601Video>(planes, rgba);
    } else {
        convert<YcbcrCoding{}>(planes, rgba);
    }
}

gpu2d::YcbcrToRgb rgbFrom(YcbcrCoding coding) noexcept {
    const Conversion by = conversionOf(coding);
    const float luma = static_cast<float>(by.luma) / fixedOne;
    const float black = -luma * static_cast<float>(by.lumaZero) / 255.0F;
    const float red = static_cast<float>(by.redFromCr) / fixedOne;
    const float greenCb = static_cast<float>(by.greenFromCb) / fixedOne;
    const float greenCr = static_cast<float>(by.greenFromCr) / fixedOne;
    const float blue = static_cast<float>(by.blueFromCb) / fixedOne;
    return gpu2d::YcbcrToRgb{
        .red = {luma, 0.0F, red, black - red * chromaZero},
        .green = {luma, -greenCb, -greenCr, black + (greenCb + greenCr) * chromaZero},
        .blue = {luma, blue, 0.0F, black - blue * chromaZero}};
}

} // namespace opensu::stream
