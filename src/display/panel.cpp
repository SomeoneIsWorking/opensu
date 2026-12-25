#include "panel.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>

namespace opensu::display {
namespace {

constexpr std::size_t baseBlockBytes = 128;
constexpr std::size_t screenSizeCm = 21;
constexpr std::size_t firstTiming = 54;
constexpr std::size_t timingBytes = 18;
constexpr std::size_t timings = 4;
constexpr float shapeTolerance = 0.1F;
constexpr int roundingMm = 10;
constexpr std::uint8_t productNameTag = 0xFC;
constexpr std::size_t descriptorTextAt = 5;
constexpr std::size_t makerAt = 8;
constexpr std::size_t productAt = 10;
constexpr std::size_t serialAt = 12;

int twelveBits(std::uint8_t low, unsigned high) noexcept {
    return static_cast<int>(unsigned{low} | (high << 8U));
}

} // namespace

Panel panelOf(std::span<const std::uint8_t> edid, bool builtIn) noexcept {
    Panel panel{.builtIn = builtIn};
    if (edid.size() < baseBlockBytes) {
        return panel;
    }
    panel.widthMm = static_cast<int>(edid[screenSizeCm]) * 10;
    panel.heightMm = static_cast<int>(edid[screenSizeCm + 1]) * 10;
    for (std::size_t index = 0; index < timings; ++index) {
        const std::span<const std::uint8_t> timing =
            edid.subspan(firstTiming + index * timingBytes, timingBytes);
        // A zero pixel clock marks a display descriptor, not a timing.
        if (timing[0] == 0 && timing[1] == 0) {
            continue;
        }
        const int widthPx = twelveBits(timing[2], unsigned{timing[4]} >> 4U);
        const int heightPx = twelveBits(timing[5], unsigned{timing[7]} >> 4U);
        const int widthMm = twelveBits(timing[12], unsigned{timing[14]} >> 4U);
        const int heightMm = twelveBits(timing[13], unsigned{timing[14]} & 0x0FU);
        if (widthPx <= 0 || heightPx <= 0 || widthMm <= 0 || heightMm <= 0) {
            continue;
        }
        const float glass = static_cast<float>(widthMm) / static_cast<float>(heightMm);
        const float mode = static_cast<float>(widthPx) / static_cast<float>(heightPx);
        if (std::abs(glass - mode) <= shapeTolerance) {
            // The centimetres are rounded, so only a clearly larger size outranks the timing's.
            if (panel.widthMm <= widthMm + roundingMm || panel.heightMm <= heightMm + roundingMm) {
                panel.widthMm = widthMm;
                panel.heightMm = heightMm;
            }
            return panel;
        }
    }
    return panel;
}

std::string monitorNameOf(std::span<const std::uint8_t> edid) {
    if (edid.size() < baseBlockBytes) {
        return {};
    }
    for (std::size_t index = 0; index < timings; ++index) {
        const std::span<const std::uint8_t> block =
            edid.subspan(firstTiming + index * timingBytes, timingBytes);
        if (block[0] != 0 || block[1] != 0 || block[3] != productNameTag) {
            continue;
        }
        const std::span<const std::uint8_t> text = block.subspan(descriptorTextAt);
        const auto end = std::ranges::find(text, std::uint8_t{'\n'});
        std::string name{text.begin(), end};
        while (!name.empty() && name.back() == ' ') {
            name.pop_back();
        }
        return name;
    }
    return {};
}

std::string screenIdentityOf(std::span<const std::uint8_t> edid) {
    if (edid.size() < baseBlockBytes) {
        return {};
    }
    // Three letters of five bits each, 1 for A, big-endian.
    const unsigned maker = (unsigned{edid[makerAt]} << 8U) | unsigned{edid[makerAt + 1]};
    std::string letters;
    for (const unsigned shift : {10U, 5U, 0U}) {
        const unsigned letter = (maker >> shift) & 0x1FU;
        if (letter < 1 || letter > 26) {
            return {};
        }
        letters += static_cast<char>('A' + letter - 1);
    }
    const unsigned product = unsigned{edid[productAt]} | (unsigned{edid[productAt + 1]} << 8U);
    std::uint32_t serial = 0;
    for (std::size_t index = 0; index < 4; ++index) {
        serial |= std::uint32_t{edid[serialAt + index]} << (8U * index);
    }
    return std::format("{}:{:04X}:{}", letters, product, serial);
}

} // namespace opensu::display
