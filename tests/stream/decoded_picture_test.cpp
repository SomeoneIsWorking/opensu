// decoded_picture: a hardware codec's pictures left where they were decoded and drawn from there by
// the GPU, as remote play's guest shows them, on frames coded elsewhere, since a Mac codes none.

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "coded_picture.hpp"
#include "gpu2d/gpu_error.hpp"
#include "gpu2d/gpu_window.hpp"
#include "gpu2d/imported_picture.hpp"
#include "stream/video_codec.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu;

constexpr int skipped = 77;
/// The codec's own loss, in mean difference per channel.
constexpr double codecLoss = 6.0;

struct Coded {
    stream::VideoCodec codec;
    const char* path;
};
constexpr std::array codedPictures{
    Coded{stream::VideoCodec::H264, OPENSU_CODED_PICTURES ".h264.bin"},
    Coded{stream::VideoCodec::Hevc, OPENSU_CODED_PICTURES ".hevc.bin"}};

[[noreturn]] void fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    std::exit(1);
}

void expect(bool holds, const char* what) {
    if (!holds) {
        fail(what);
    }
}

/// `packets`' frame, sent as frame `number`, decoded into `memory`.
stream::Picture decode(stream::VideoDecoder& decoder,
                       std::vector<stream::wire::VideoPacket> packets, std::uint32_t number,
                       stream::PictureMemory memory) {
    bool whole = false;
    for (stream::wire::VideoPacket& packet : packets) {
        packet.frame = number;
        whole = decoder.push(packet);
    }
    expect(whole, "its last packet makes the frame whole");
    stream::Picture picture;
    expect(decoder.decode(picture, memory), "the frame decodes");
    return picture;
}

void picturesAreDrawnWhereTheyLie(const gpu2d::GpuWindow& window, const Coded& coded) {
    const std::string name{stream::nameOf(coded.codec)};
    const test::Nv12 source = test::testPicture(256, 144);
    const std::vector<stream::wire::VideoPacket> packets = test::readPackets(coded.path);
    const std::unique_ptr<stream::VideoDecoder> decoder = stream::openDecoder(coded.codec);

    const stream::Picture readBack = decode(*decoder, packets, 1, stream::PictureMemory::Cpu);
    const double readError = test::meanError(source, readBack.rgba);
    std::printf("decoded_picture: %s read back, mean error %.3f\n", name.c_str(), readError);
    expect(readError < codecLoss, "a picture read back is the one coded");

    if (!window.importsPictures()) {
#ifdef __APPLE__
        fail("Metal imports pictures: this SDL lacks the fork's IOSurface textures");
#else
        std::printf("decoded_picture: this device imports no picture\n");
        return;
#endif
    }
    gpu2d::ImportedPicture drawn{window.device()};
    // More frames than a decoder's pool holds, so a surface comes back once it is let go.
    constexpr std::uint32_t frames = 60;
    double worst = 0;
    for (std::uint32_t number = 2; number <= frames; ++number) {
        stream::Picture picture = decode(*decoder, packets, number, stream::PictureMemory::Gpu);
        if (!picture.imported) {
            fail("a picture stays where it was decoded");
        }
        expect(picture.rgba.empty(), "and is not read back");
        drawn.show(std::move(*picture.imported), stream::rgbFrom(picture.coding));
        worst = std::max(worst, test::meanError(source, drawn.read().rgba));
    }
    std::printf("decoded_picture: %s drawn from where it lies, worst mean error %.3f\n",
                name.c_str(), worst);
    expect(worst < codecLoss, "a picture drawn from where it lies is the one coded");
}

} // namespace

int main() try {
    std::optional<gpu2d::GpuWindow> window;
    try {
        window.emplace(gpu2d::WindowOptions{
            .title = "decoded_picture", .width = 64, .height = 64, .hidden = true});
    } catch (const gpu2d::GpuError& none) {
        std::printf("decoded_picture: no window here: %s\n", none.what());
        return skipped;
    }
    const stream::VideoCodecs decodable = stream::decodableHere();
    bool any = false;
    for (const Coded& coded : codedPictures) {
        if (!stream::holds(decodable, coded.codec)) {
            std::printf("decoded_picture: %s is not decoded here\n",
                        std::string{stream::nameOf(coded.codec)}.c_str());
            continue;
        }
        picturesAreDrawnWhereTheyLie(*window, coded);
        any = true;
    }
    return any ? 0 : skipped;
} catch (...) {
    return opensu::test::escaped();
}
