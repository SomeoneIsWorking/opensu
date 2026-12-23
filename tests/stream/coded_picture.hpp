// coded_picture — a test picture, what a decoder made of it measured against it, and one coded
// frame of it kept in a file, for the systems that decode a codec and code none.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "stream/stream_wire.hpp"
#include "stream/video_codec.hpp"

namespace opensu::test {

/// A 4:2:0 picture as Gamescope gives it: luma rows, then interleaved chroma, `stride` apart.
struct Nv12 {
    int width{0};
    int height{0};
    std::size_t stride{0};
    std::vector<std::uint8_t> luma;
    std::vector<std::uint8_t> chroma;
};

inline Nv12 testPicture(int width, int height) {
    Nv12 picture{.width = width,
                 .height = height,
                 .stride = static_cast<std::size_t>(width) + 64,
                 .luma = {},
                 .chroma = {}};
    picture.luma.resize(picture.stride * static_cast<std::size_t>(height));
    picture.chroma.resize(picture.stride * static_cast<std::size_t>(height / 2));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const bool square = x >= 40 && x < 104 && y >= 30 && y < 94;
            picture
                .luma[static_cast<std::size_t>(y) * picture.stride + static_cast<std::size_t>(x)] =
                static_cast<std::uint8_t>(square ? 235 : (x + y) % 200 + 20);
        }
    }
    for (int y = 0; y < height / 2; ++y) {
        for (int x = 0; x < width / 2; ++x) {
            const std::size_t at =
                static_cast<std::size_t>(y) * picture.stride + 2 * static_cast<std::size_t>(x);
            picture.chroma[at] = static_cast<std::uint8_t>(64 + x % 128);
            picture.chroma[at + 1] = static_cast<std::uint8_t>(192 - y % 128);
        }
    }
    return picture;
}

/// `coded` as the packets the host sends of frame `number`.
inline std::vector<stream::wire::VideoPacket> packetsOf(const stream::CodedFrame& coded,
                                                        std::uint32_t number, const Nv12& source,
                                                        stream::VideoCodec codec) {
    std::vector<stream::wire::VideoPacket> packets;
    packets.reserve(coded.packets.size());
    for (std::size_t i = 0; i < coded.packets.size(); ++i) {
        packets.push_back(
            stream::wire::VideoPacket{.frame = number,
                                      .width = static_cast<std::uint16_t>(source.width),
                                      .height = static_cast<std::uint16_t>(source.height),
                                      .codec = static_cast<std::uint8_t>(codec),
                                      .key = coded.key,
                                      .part = static_cast<std::uint16_t>(i),
                                      .parts = static_cast<std::uint16_t>(coded.packets.size()),
                                      .data = coded.packets[i]});
    }
    return packets;
}

inline stream::CapturedFrame captured(const Nv12& source) {
    return stream::CapturedFrame{.width = source.width,
                                 .height = source.height,
                                 .stride = source.stride,
                                 .luma = source.luma,
                                 .chroma = source.chroma,
                                 .capturedUs = 0};
}

/// The mean difference per channel between `rgba` and `source` through the one colour conversion.
inline double meanError(const Nv12& source, std::span<const std::uint8_t> rgba) {
    std::vector<std::uint8_t> expected;
    stream::rgbaFromYcbcr(stream::YcbcrPlanes{.luma = source.luma,
                                              .blue = source.chroma,
                                              .red = std::span{source.chroma}.subspan(1),
                                              .width = source.width,
                                              .height = source.height,
                                              .lumaStride = source.stride,
                                              .chromaStride = source.stride,
                                              .chromaStep = 2},
                          expected);
    if (expected.size() != rgba.size()) {
        return 255.0;
    }
    double error = 0;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        error += std::abs(static_cast<int>(expected[i]) - static_cast<int>(rgba[i]));
    }
    return error / static_cast<double>(expected.size());
}

/// `packets` as written to the wire, each after its length in 4 little-endian bytes.
inline void writePackets(const char* path, const std::vector<stream::wire::VideoPacket>& packets) {
    std::ofstream file{path, std::ios::binary};
    for (const stream::wire::VideoPacket& packet : packets) {
        const std::string bytes = stream::wire::write(packet);
        for (unsigned shift = 0; shift < 32U; shift += 8U) {
            file.put(static_cast<char>((bytes.size() >> shift) & 0xffU));
        }
        file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    }
    if (!file.good()) {
        throw std::runtime_error{"the coded picture is not written"};
    }
}

/// The packets `writePackets` wrote.
inline std::vector<stream::wire::VideoPacket> readPackets(const char* path) {
    std::ifstream file{path, std::ios::binary};
    const std::string all{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
    std::vector<stream::wire::VideoPacket> packets;
    for (std::size_t at = 0; at + 4 <= all.size();) {
        std::size_t length = 0;
        for (std::size_t i = 0; i < 4; ++i) {
            length |= static_cast<std::size_t>(static_cast<unsigned char>(all[at + i])) << (8 * i);
        }
        at += 4;
        std::optional<stream::wire::VideoPacket> packet =
            stream::wire::readVideoPacket(std::string_view{all}.substr(at, length));
        if (!packet) {
            throw std::runtime_error{"a packet of the coded picture does not read back"};
        }
        packets.push_back(std::move(*packet));
        at += length;
    }
    if (packets.empty()) {
        throw std::runtime_error{"the coded picture is not there"};
    }
    return packets;
}

} // namespace opensu::test
