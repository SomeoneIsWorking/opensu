// The hardware codecs through VideoToolbox, decoding only: a Mac hosts nothing. HEVC and H.264
// from the host's Annex B stream: each key frame's parameter sets make the format description, the
// rest goes in as length-prefixed NAL units. The hardware decodes to NV12, in the range the stream
// says, in an IOSurface: left there for the guest's GPU to sample, or read back as RGBA.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <CoreFoundation/CoreFoundation.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <IOSurface/IOSurfaceRef.h>
#include <VideoToolbox/VideoToolbox.h>

#include "codec_backends.hpp"
#include "lucent/log.h"
#include "predicted_frames.hpp"

namespace opensu::stream::backend {
namespace {

/// The bytes before each NAL unit in a sample: its length, big-endian.
constexpr int lengthBytes = 4;

struct CfRelease {
    void operator()(CFTypeRef object) const noexcept {
        CFRelease(object);
    }
};
template <typename T> using Cf = std::unique_ptr<std::remove_pointer_t<T>, CfRelease>;

struct SessionRelease {
    void operator()(VTDecompressionSessionRef session) const noexcept {
        VTDecompressionSessionInvalidate(session);
        CFRelease(session);
    }
};
using Session = std::unique_ptr<std::remove_pointer_t<VTDecompressionSessionRef>, SessionRelease>;

CMVideoCodecType typeOf(VideoCodec codec) {
    switch (codec) {
    case VideoCodec::Hevc:
        return kCMVideoCodecType_HEVC;
    case VideoCodec::H264:
        return kCMVideoCodecType_H264;
    case VideoCodec::Av1:
    case VideoCodec::PyroWave:
        break;
    }
    throw std::runtime_error{"VideoToolbox does not decode " + std::string{nameOf(codec)} +
                             " here"};
}

/// The NAL units of an Annex B stream, start codes cut off.
std::vector<std::span<const std::uint8_t>> nalUnits(std::span<const std::uint8_t> stream) {
    std::vector<std::span<const std::uint8_t>> units;
    std::size_t start = 0;
    bool inUnit = false;
    for (std::size_t i = 0; i + 2 < stream.size(); ++i) {
        if (stream[i] != 0 || stream[i + 1] != 0 || stream[i + 2] != 1) {
            continue;
        }
        if (inUnit) {
            std::size_t end = i;
            // A four-byte start code's leading zero belongs to it, not the unit before.
            if (end > start && stream[end - 1] == 0) {
                --end;
            }
            units.push_back(stream.subspan(start, end - start));
        }
        start = i + 3;
        inUnit = true;
        i += 2;
    }
    if (inUnit && start < stream.size()) {
        units.push_back(stream.subspan(start));
    }
    return units;
}

/// HEVC's VPS, SPS and PPS (types 32 to 34); H.264's SPS and PPS (7 and 8).
bool parameterSet(VideoCodec codec, std::span<const std::uint8_t> unit) {
    if (unit.empty()) {
        return false;
    }
    if (codec == VideoCodec::Hevc) {
        const unsigned type = (unit[0] >> 1U) & 0x3FU;
        return type >= 32 && type <= 34;
    }
    const unsigned type = unit[0] & 0x1FU;
    return type == 7 || type == 8;
}

/// An access unit delimiter, which a sample does not carry.
bool delimiter(VideoCodec codec, std::span<const std::uint8_t> unit) {
    if (unit.empty()) {
        return false;
    }
    return codec == VideoCodec::Hevc ? ((unit[0] >> 1U) & 0x3FU) == 35 : (unit[0] & 0x1FU) == 9;
}

/// How the stream behind `format` says its samples stand for colours; BT.709 when it names no
/// matrix, video range unless it says full.
YcbcrCoding codingOf(CMVideoFormatDescriptionRef format) {
    const CFTypeRef matrix =
        CMFormatDescriptionGetExtension(format, kCMFormatDescriptionExtension_YCbCrMatrix);
    const CFTypeRef full =
        CMFormatDescriptionGetExtension(format, kCMFormatDescriptionExtension_FullRangeVideo);
    const bool bt601 =
        matrix != nullptr && CFEqual(matrix, kCMFormatDescriptionYCbCrMatrix_ITU_R_601_4) != 0;
    return YcbcrCoding{.matrix = bt601 ? YcbcrMatrix::Bt601 : YcbcrMatrix::Bt709,
                       .fullRange = full != nullptr && CFEqual(full, kCFBooleanTrue) != 0};
}

Cf<CFMutableDictionaryRef> dictionary() {
    return Cf<CFMutableDictionaryRef>{CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks)};
}

/// A picture's memory open for the CPU to read.
class Reading {
  public:
    explicit Reading(CVPixelBufferRef image) : image_{image} {
        if (CVPixelBufferLockBaseAddress(image_, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess) {
            throw std::runtime_error{"VideoToolbox: no pixels for a frame"};
        }
    }
    Reading(const Reading&) = delete;
    Reading& operator=(const Reading&) = delete;
    Reading(Reading&&) = delete;
    Reading& operator=(Reading&&) = delete;
    ~Reading() {
        CVPixelBufferUnlockBaseAddress(image_, kCVPixelBufferLock_ReadOnly);
    }

    [[nodiscard]] std::size_t stride(std::size_t plane) const {
        return CVPixelBufferGetBytesPerRowOfPlane(image_, plane);
    }
    /// The first `rows` rows of `plane`.
    [[nodiscard]] std::span<const std::uint8_t> rows(std::size_t plane, int rows) const {
        const auto* base =
            static_cast<const std::uint8_t*>(CVPixelBufferGetBaseAddressOfPlane(image_, plane));
        if (base == nullptr) {
            throw std::runtime_error{"VideoToolbox: no pixels for a frame"};
        }
        return {base, stride(plane) * static_cast<std::size_t>(rows)};
    }

  private:
    CVPixelBufferRef image_;
};

class Decoder final : public VideoDecoder {
  public:
    explicit Decoder(VideoCodec codec) : codec_{codec} {
        static_cast<void>(typeOf(codec));
    }
    Decoder(const Decoder&) = delete;
    Decoder& operator=(const Decoder&) = delete;
    Decoder(Decoder&&) = delete;
    Decoder& operator=(Decoder&&) = delete;
    ~Decoder() override = default;

    bool push(const wire::VideoPacket& packet) override {
        return frames_.push(packet);
    }

    bool decode(Picture& picture, PictureMemory memory) override {
        const std::string coded = frames_.coded();
        const std::span bytes{reinterpret_cast<const std::uint8_t*>(coded.data()), coded.size()};
        std::vector<std::span<const std::uint8_t>> sets;
        std::vector<std::uint8_t> sample;
        for (const std::span<const std::uint8_t> unit : nalUnits(bytes)) {
            if (parameterSet(codec_, unit)) {
                sets.push_back(unit);
            } else if (!delimiter(codec_, unit) && !unit.empty()) {
                const auto size = static_cast<std::uint32_t>(unit.size());
                for (int shift = (lengthBytes - 1) * 8; shift >= 0; shift -= 8) {
                    sample.push_back(
                        static_cast<std::uint8_t>(size >> static_cast<unsigned>(shift)));
                }
                sample.insert(sample.end(), unit.begin(), unit.end());
            }
        }
        if (!sets.empty()) {
            describe(sets);
        }
        if (!session_ || sample.empty()) {
            frames_.lost();
            return false;
        }
        if (!decodeSample(sample)) {
            return false;
        }
        if (memory != PictureMemory::Gpu || !handOver(picture)) {
            read(picture);
        }
        return true;
    }

    [[nodiscard]] bool intraOnly() const noexcept override {
        return false;
    }

    [[nodiscard]] bool awaitingKey() const noexcept override {
        return frames_.awaitingKey();
    }

    [[nodiscard]] std::string_view backend() const noexcept override {
        return "VideoToolbox";
    }

  private:
    /// A format description from a key frame's parameter sets, and a session for it when the one
    /// open cannot take it.
    void describe(const std::vector<std::span<const std::uint8_t>>& sets) {
        std::vector<const std::uint8_t*> pointers;
        std::vector<std::size_t> sizes;
        for (const std::span<const std::uint8_t> set : sets) {
            pointers.push_back(set.data());
            sizes.push_back(set.size());
        }
        CMVideoFormatDescriptionRef made = nullptr;
        const OSStatus status = codec_ == VideoCodec::Hevc
                                    ? CMVideoFormatDescriptionCreateFromHEVCParameterSets(
                                          kCFAllocatorDefault, pointers.size(), pointers.data(),
                                          sizes.data(), lengthBytes, nullptr, &made)
                                    : CMVideoFormatDescriptionCreateFromH264ParameterSets(
                                          kCFAllocatorDefault, pointers.size(), pointers.data(),
                                          sizes.data(), lengthBytes, &made);
        if (status != noErr) {
            throw std::runtime_error{"VideoToolbox cannot describe the stream's parameter sets: " +
                                     std::to_string(status)};
        }
        Cf<CMVideoFormatDescriptionRef> format{made};
        const YcbcrCoding coding = codingOf(made);
        if (session_ && coding == coding_ &&
            VTDecompressionSessionCanAcceptFormatDescription(session_.get(), made)) {
            format_ = std::move(format);
            return;
        }
        open(made, coding);
        format_ = std::move(format);
        coding_ = coding;
    }

    void open(CMVideoFormatDescriptionRef format, YcbcrCoding coding) {
        session_.reset();
        const Cf<CFMutableDictionaryRef> specification = dictionary();
        CFDictionarySetValue(specification.get(),
                             kVTVideoDecoderSpecification_RequireHardwareAcceleratedVideoDecoder,
                             kCFBooleanTrue);
        // The range the stream has, so that nothing converts the picture.
        const auto nv12 = static_cast<std::int32_t>(
            coding.fullRange ? kCVPixelFormatType_420YpCbCr8BiPlanarFullRange
                             : kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange);
        const Cf<CFNumberRef> pixelFormat{
            CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &nv12)};
        const Cf<CFMutableDictionaryRef> surface = dictionary();
        const Cf<CFMutableDictionaryRef> destination = dictionary();
        CFDictionarySetValue(destination.get(), kCVPixelBufferPixelFormatTypeKey,
                             pixelFormat.get());
        CFDictionarySetValue(destination.get(), kCVPixelBufferIOSurfacePropertiesKey,
                             surface.get());
        CFDictionarySetValue(destination.get(), kCVPixelBufferMetalCompatibilityKey,
                             kCFBooleanTrue);
        const VTDecompressionOutputCallbackRecord callback{.decompressionOutputCallback = &decoded,
                                                           .decompressionOutputRefCon = this};
        VTDecompressionSessionRef made = nullptr;
        const OSStatus status = VTDecompressionSessionCreate(
            kCFAllocatorDefault, format, specification.get(), destination.get(), &callback, &made);
        if (status != noErr) {
            throw std::runtime_error{"VideoToolbox has no hardware decoder of " +
                                     std::string{nameOf(codec_)} + ": " + std::to_string(status)};
        }
        session_.reset(made);
        const CMVideoDimensions size = CMVideoFormatDescriptionGetDimensions(format);
        lucent::info("video", "VideoToolbox decodes {} at {}x{}, {}, {} range", nameOf(codec_),
                     size.width, size.height,
                     coding.matrix == YcbcrMatrix::Bt601 ? "BT.601" : "BT.709",
                     coding.fullRange ? "full" : "video");
    }

    /// Decodes `bytes`, one access unit, into `image_`; false when that gave no picture.
    bool decodeSample(std::vector<std::uint8_t>& bytes) {
        CMBlockBufferRef blockMade = nullptr;
        if (CMBlockBufferCreateWithMemoryBlock(kCFAllocatorDefault, nullptr, bytes.size(),
                                               kCFAllocatorDefault, nullptr, 0, bytes.size(), 0,
                                               &blockMade) != kCMBlockBufferNoErr) {
            throw std::runtime_error{"VideoToolbox: no block buffer for a frame"};
        }
        const Cf<CMBlockBufferRef> block{blockMade};
        CMBlockBufferReplaceDataBytes(bytes.data(), block.get(), 0, bytes.size());
        CMSampleBufferRef sampleMade = nullptr;
        const std::size_t size = bytes.size();
        if (CMSampleBufferCreateReady(kCFAllocatorDefault, block.get(), format_.get(), 1, 0,
                                      nullptr, 1, &size, &sampleMade) != noErr) {
            throw std::runtime_error{"VideoToolbox: no sample buffer for a frame"};
        }
        const Cf<CMSampleBufferRef> sample{sampleMade};
        status_ = noErr;
        image_.reset();
        VTDecodeInfoFlags info = 0;
        // No flags: decoded before the call returns, through `decoded`.
        const OSStatus status =
            VTDecompressionSessionDecodeFrame(session_.get(), sample.get(), 0, nullptr, &info);
        if (status != noErr || status_ != noErr || !image_) {
            lucent::warn("video", "VideoToolbox did not decode a frame: {} {}", status, status_);
            frames_.lost();
            return false;
        }
        return true;
    }

    static void decoded(void* self, void* /*frame*/, OSStatus status, VTDecodeInfoFlags /*flags*/,
                        CVImageBufferRef image, CMTime /*shown*/, CMTime /*lasts*/) {
        auto* decoder = static_cast<Decoder*>(self);
        decoder->status_ = status;
        if (status == noErr && image != nullptr) {
            decoder->image_.reset(CVPixelBufferRetain(image));
        }
    }

    /// `image_` as planes of its IOSurface in `picture`, which keeps it out of the decoder's pool;
    /// false when it lies in none.
    bool handOver(Picture& picture) {
        IOSurfaceRef surface = CVPixelBufferGetIOSurface(image_.get());
        if (surface == nullptr) {
            return false;
        }
        picture.width = codedSide(static_cast<int>(CVPixelBufferGetWidth(image_.get())));
        picture.height = codedSide(static_cast<int>(CVPixelBufferGetHeight(image_.get())));
        picture.rgba.clear();
        picture.coding = coding_;
        picture.imported =
            gpu2d::ImportedYcbcr{.luma = gpu2d::IosurfacePlane{.surface = surface, .index = 0},
                                 .chroma = gpu2d::IosurfacePlane{.surface = surface, .index = 1},
                                 .width = picture.width,
                                 .height = picture.height,
                                 .owner = std::move(image_)};
        return true;
    }

    /// `image_` read back as RGBA rows, top first.
    void read(Picture& picture) const {
        const Reading reading{image_.get()};
        picture.width = codedSide(static_cast<int>(CVPixelBufferGetWidth(image_.get())));
        picture.height = codedSide(static_cast<int>(CVPixelBufferGetHeight(image_.get())));
        picture.imported.reset();
        const std::span<const std::uint8_t> chroma = reading.rows(1, picture.height / 2);
        rgbaFromYcbcr(YcbcrPlanes{.luma = reading.rows(0, picture.height),
                                  .blue = chroma,
                                  .red = chroma.subspan(1),
                                  .width = picture.width,
                                  .height = picture.height,
                                  .lumaStride = reading.stride(0),
                                  .chromaStride = reading.stride(1),
                                  .chromaStep = 2,
                                  .coding = coding_},
                      picture.rgba);
    }

    VideoCodec codec_;
    PredictedFrames frames_;
    Cf<CMVideoFormatDescriptionRef> format_;
    /// What `session_` decodes to.
    YcbcrCoding coding_;
    Session session_;
    /// What the output callback gave for the frame being decoded.
    OSStatus status_{noErr};
    Cf<CVPixelBufferRef> image_;
};

} // namespace

VideoCodecs hardwareEncoders() {
    return 0;
}

VideoCodecs hardwareDecoders() {
    VideoCodecs codecs = 0;
    for (const VideoCodec codec : {VideoCodec::Hevc, VideoCodec::H264}) {
        if (VTIsHardwareDecodeSupported(typeOf(codec))) {
            codecs |= codecBit(codec);
        }
    }
    return codecs;
}

std::unique_ptr<VideoEncoder> openHardwareEncoder(VideoCodec codec) {
    throw std::runtime_error{"this system codes no " + std::string{nameOf(codec)}};
}

std::unique_ptr<VideoDecoder> openHardwareDecoder(VideoCodec codec) {
    return std::make_unique<Decoder>(codec);
}

gpu2d::ImportedYcbcr uploadPicture(const CapturedFrame& /*frame*/) {
    throw std::runtime_error{"this system has no hardware encoder to hand a picture to"};
}

} // namespace opensu::stream::backend
