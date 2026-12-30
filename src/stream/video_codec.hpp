// video_codec — remote play's pictures, coded one of two ways: PyroWave (Vulkan compute wavelets,
// every frame on its own, 100 to 200 Mbit/s: a wired link) or a hardware codec through VA-API
// (AV1, HEVC or H.264, frames built on the ones before, a few tens of Mbit/s: Wi-Fi). Each frame
// is cut into packets that each go in one datagram, and on the guest decoded once all of a frame's
// packets came. A PyroWave frame that lost one is dropped alone; a hardware codec's frames are
// dropped from the loss until the next key frame, which the guest asks for. Planes are YCbCr
// 4:2:0, coded BT.709 full range. A hardware decoder can leave its picture where it decoded it, in
// DMA-BUFs or an IOSurface the guest's GPU samples, instead of reading it back.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/imported_picture.hpp"
#include "link_way.hpp"
#include "stage_capture.hpp"
#include "stream_wire.hpp"

namespace opensu::stream {

/// The frames a second the host captures and codes at.
inline constexpr int videoFramesPerSecond = 60;

/// How a frame is coded; the value is what `wire::VideoPacket::codec` carries.
enum class VideoCodec : std::uint8_t {
    PyroWave = 0,
    H264 = 1,
    Hevc = 2,
    Av1 = 3,
};
/// The hardware codecs, the one preferred first.
inline constexpr std::array hardwareCodecs{VideoCodec::Av1, VideoCodec::Hevc, VideoCodec::H264};

/// A set of codecs, bit `VideoCodec` value.
using VideoCodecs = std::uint8_t;
[[nodiscard]] constexpr VideoCodecs codecBit(VideoCodec codec) noexcept {
    return static_cast<VideoCodecs>(1U << static_cast<unsigned>(codec));
}
[[nodiscard]] constexpr bool holds(VideoCodecs codecs, VideoCodec codec) noexcept {
    return (unsigned{codecs} & unsigned{codecBit(codec)}) != 0U;
}
[[nodiscard]] constexpr VideoCodecs adding(VideoCodecs codecs, VideoCodec codec) noexcept {
    return static_cast<VideoCodecs>(unsigned{codecs} | unsigned{codecBit(codec)});
}
[[nodiscard]] constexpr VideoCodecs without(VideoCodecs codecs, VideoCodec codec) noexcept {
    return static_cast<VideoCodecs>(unsigned{codecs} & ~unsigned{codecBit(codec)});
}
/// "pyrowave", "h264", "hevc" or "av1".
[[nodiscard]] std::string_view nameOf(VideoCodec codec) noexcept;

/// The codecs this machine codes: PyroWave where it is built, and each hardware codec its driver
/// encodes.
[[nodiscard]] VideoCodecs encodableHere();
/// The codecs remote play's host codes here: those that take the stage's pictures where they lie
/// (`VideoEncoder::takesPictures`), the hardware codecs where there is a stage. Not PyroWave, which
/// reads planes.
[[nodiscard]] VideoCodecs hostableHere();
/// The codecs this machine decodes: PyroWave where its GPU can make a decoder, which this tries,
/// and each hardware codec.
[[nodiscard]] VideoCodecs decodableHere();

/// One coded frame: its packets in order, each at most `videoPacketBytes` of the encoder's way.
struct CodedFrame {
    std::vector<std::string> packets;
    /// Whether it needs no frame before it.
    bool key{false};
};

class VideoEncoder {
  public:
    VideoEncoder() = default;
    virtual ~VideoEncoder() = default;
    VideoEncoder(const VideoEncoder&) = delete;
    VideoEncoder& operator=(const VideoEncoder&) = delete;
    VideoEncoder(VideoEncoder&&) = delete;
    VideoEncoder& operator=(VideoEncoder&&) = delete;

    /// Cuts the frames from now on into packets for `way`.
    void packetsFor(LinkWay way) noexcept {
        way_ = way;
    }

    /// `frame`'s planes coded for about `bitsPerSecond` at 60 frames a second, a key frame when
    /// `key`; PyroWave's way in. Its width and height are cut to even ones. Throws
    /// `std::runtime_error` when the codec fails or reads no planes.
    [[nodiscard]] virtual CodedFrame encode(const CapturedFrame& /*frame*/,
                                            std::uint64_t /*bitsPerSecond*/, bool /*key*/) {
        throw std::runtime_error{"this codec reads no planes"};
    }

    /// Whether it codes a picture where it lies (`encodePicture`), which remote play's host needs:
    /// the stage's frames never leave the GPU.
    [[nodiscard]] virtual bool takesPictures() const noexcept {
        return false;
    }
    /// `picture`, NV12 in DMA-BUFs (Gamescope's), coded as `encode` codes planes but read where it
    /// lies: the hardware codecs' only way in. Its `owner` is held until the codec is done with
    /// it. Throws `std::runtime_error` when the codec fails or takes no pictures.
    [[nodiscard]] virtual CodedFrame encodePicture(const gpu2d::ImportedYcbcr& /*picture*/,
                                                   std::uint64_t /*bitsPerSecond*/, bool /*key*/) {
        throw std::runtime_error{"this codec takes no pictures"};
    }

  protected:
    [[nodiscard]] LinkWay way() const noexcept {
        return way_;
    }
    [[nodiscard]] std::size_t packetBytes() const noexcept {
        return videoPacketBytes(way_);
    }

  private:
    LinkWay way_{LinkWay::Lan};
};
/// A picture side as a 4:2:0 codec takes it: even, its odd pixel dropped.
[[nodiscard]] constexpr int codedSide(int pixels) noexcept {
    return pixels - pixels % 2;
}

/// An encoder for `codec`, a hardware codec's in a process of its own (`video_coder.hpp`), so the
/// program has to run that one; throws `std::runtime_error` saying why there is none.
[[nodiscard]] std::unique_ptr<VideoEncoder> openEncoder(VideoCodec codec);

/// `frame` put in GPU memory and handed out as a DMA-BUF picture, as the stage hands out
/// Gamescope's: what the hardware codecs' tests code. Throws `std::runtime_error` where no
/// hardware codec encodes.
[[nodiscard]] gpu2d::ImportedYcbcr gpuPicture(const CapturedFrame& frame);

/// The matrix a picture's colours were coded with.
enum class YcbcrMatrix : std::uint8_t { Bt709, Bt601 };
/// How a picture's samples stand for its colours; the default is what the hosts code.
struct YcbcrCoding {
    YcbcrMatrix matrix{YcbcrMatrix::Bt709};
    /// Samples take all of 0 to 255; else luma 16 to 235 and chroma 16 to 240.
    bool fullRange{true};

    bool operator==(const YcbcrCoding&) const = default;
};

/// A decoded picture: straight RGBA, rows top first; or, left where a hardware decoder wrote it,
/// its planes in the GPU's memory (`rgba` empty).
struct Picture {
    int width{0};
    int height{0};
    std::vector<std::uint8_t> rgba;
    std::optional<gpu2d::ImportedYcbcr> imported;
    /// How the samples of `imported` stand for its colours.
    YcbcrCoding coding{};
    /// A frame generated between two, left where the generator wrote it.
    std::optional<gpu2d::ImportedRgba> generated;
    /// The frame this shows, from a decoder that gives pictures after later frames went in.
    std::optional<std::uint32_t> frame;
};

/// Where a decoder leaves its picture: read back into `Picture::rgba`, or in the GPU's memory
/// (`Picture::imported`) where the decoder can (VA-API, VideoToolbox; the others read back either
/// way).
enum class PictureMemory : std::uint8_t {
    Cpu,
    Gpu,
};

class VideoDecoder {
  public:
    VideoDecoder() = default;
    virtual ~VideoDecoder() = default;
    VideoDecoder(const VideoDecoder&) = delete;
    VideoDecoder& operator=(const VideoDecoder&) = delete;
    VideoDecoder(VideoDecoder&&) = delete;
    VideoDecoder& operator=(VideoDecoder&&) = delete;

    /// Takes one packet of its codec; true once its frame has all of its packets and can be
    /// decoded. A frame begun after one still missing packets drops that one.
    virtual bool push(const wire::VideoPacket& packet) = 0;
    /// Decodes the frame `push` said was whole into `picture`, left in `memory`; false when the
    /// codec gave no picture for it. Throws `std::runtime_error` when the codec fails.
    virtual bool decode(Picture& picture, PictureMemory memory) = 0;
    /// Whether frames went in that have not come out; `collect` is then asked until they have.
    [[nodiscard]] virtual bool behind() const noexcept {
        return false;
    }
    /// A picture of a frame that went in earlier, without waiting; false when none is ready.
    virtual bool collect(Picture& /*picture*/) {
        return false;
    }
    /// Whether every frame is coded on its own, so one may be skipped without harm.
    [[nodiscard]] virtual bool intraOnly() const noexcept = 0;
    /// Whether a loss left it waiting for a key frame, decoding nothing until one comes.
    [[nodiscard]] virtual bool awaitingKey() const noexcept = 0;
    /// What decodes: the library or the platform's API, for the log.
    [[nodiscard]] virtual std::string_view backend() const noexcept = 0;
};
/// Why this build decodes no video at all; empty when it has a decoder.
[[nodiscard]] std::string decoderMissing();
/// A decoder for `codec`; throws `std::runtime_error` saying why there is none.
[[nodiscard]] std::unique_ptr<VideoDecoder> openDecoder(VideoCodec codec);

/// A 4:2:0 picture's planes, `width` and `height` even; each chroma plane is
/// half the size each way. Rows are `lumaStride` and `chromaStride` bytes apart, and chroma
/// samples `chromaStep` apart: 1 for separate planes, 2 for NV12's interleaved one (`blue` from its
/// first byte, `red` from its second).
struct YcbcrPlanes {
    std::span<const std::uint8_t> luma;
    std::span<const std::uint8_t> blue;
    std::span<const std::uint8_t> red;
    int width{0};
    int height{0};
    std::size_t lumaStride{0};
    std::size_t chromaStride{0};
    std::size_t chromaStep{1};
    YcbcrCoding coding{};
};

/// The RGBA of `planes`.
void rgbaFromYcbcr(const YcbcrPlanes& planes, std::vector<std::uint8_t>& rgba);
/// The same conversion on the GPU, for samples in [0, 1].
[[nodiscard]] gpu2d::YcbcrToRgb rgbFrom(YcbcrCoding coding) noexcept;

} // namespace opensu::stream
