// The hardware codecs through libavcodec's VA-API encoders and hwaccel decoders, on the GPU's
// first DRM render node VA-API opens. Low latency: no B-frames, one frame in flight, a constant
// rate with a two-frame buffer, a key frame every five seconds or when asked. Remote play's host
// hands the stage's DMA-BUFs in, imported as VA surfaces and coded where they lie. A decoded
// picture is read back, or exported as DMA-BUFs for the guest's GPU to sample where it lies.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/hwcontext.h>
#include <libavutil/hwcontext_drm.h>
#include <libavutil/hwcontext_vaapi.h>
#include <libavutil/opt.h>
}
#include <unistd.h>
#include <va/va.h>

#include "codec_backends.hpp"
#include "lucent/log.h"
#include "predicted_frames.hpp"

namespace opensu::stream::backend {
namespace {

/// A key frame at least this often, so a guest that missed one's request recovers.
constexpr int keyFrameEvery = 5 * videoFramesPerSecond;
/// The rate a running encoder is reopened for, as a share of the one it codes at.
constexpr double reopenShare = 0.2;
/// Surfaces the guest may hold past the decoder's own: the newest, the one waiting to be shown,
/// those the GPU still reads and the three real frames frame generation keeps.
constexpr int surfacesHeld = 8;

std::string errorText(int error) {
    std::array<char, AV_ERROR_MAX_STRING_SIZE> text{};
    av_strerror(error, text.data(), text.size());
    return text.data();
}

void check(int result, const char* what) {
    if (result < 0) {
        throw std::runtime_error{std::string{"VA-API cannot "} + what + ": " + errorText(result)};
    }
}

struct BufferUnref {
    void operator()(AVBufferRef* buffer) const noexcept {
        av_buffer_unref(&buffer);
    }
};
using Buffer = std::unique_ptr<AVBufferRef, BufferUnref>;
struct ContextFree {
    void operator()(AVCodecContext* context) const noexcept {
        avcodec_free_context(&context);
    }
};
using Context = std::unique_ptr<AVCodecContext, ContextFree>;
struct FrameFree {
    void operator()(AVFrame* frame) const noexcept {
        av_frame_free(&frame);
    }
};
using Frame = std::unique_ptr<AVFrame, FrameFree>;
struct PacketFree {
    void operator()(AVPacket* packet) const noexcept {
        av_packet_free(&packet);
    }
};
using Packet = std::unique_ptr<AVPacket, PacketFree>;

/// DRM_FORMAT_NV12: the luma plane, then Cb and Cr interleaved.
constexpr std::uint32_t drmNv12 = 0x3231564E;

/// `picture`'s planes described in `frame`, a DRM PRIME frame, whose description holds
/// `picture.owner` until libavcodec lets go of it.
void describe(AVFrame& frame, const gpu2d::ImportedYcbcr& picture) {
    auto* description =
        static_cast<AVDRMFrameDescriptor*>(av_mallocz(sizeof(AVDRMFrameDescriptor)));
    if (description == nullptr) {
        throw std::bad_alloc{};
    }
    auto* owner = new std::shared_ptr<const void>{picture.owner};
    AVBufferRef* held = av_buffer_create(
        reinterpret_cast<std::uint8_t*>(description), sizeof(AVDRMFrameDescriptor),
        [](void* opaque, std::uint8_t* data) {
            delete static_cast<std::shared_ptr<const void>*>(opaque);
            av_free(data);
        },
        owner, 0);
    if (held == nullptr) {
        delete owner;
        av_free(description);
        throw std::bad_alloc{};
    }
    frame.buf[0] = held;
    frame.data[0] = reinterpret_cast<std::uint8_t*>(description);
    const auto object = [description](const gpu2d::DmabufPlane& plane) {
        for (int at = 0; at < description->nb_objects; ++at) {
            if (description->objects[at].fd == plane.fd) {
                return at;
            }
        }
        AVDRMObjectDescriptor& added = description->objects[description->nb_objects];
        added.fd = plane.fd;
        const off_t end = ::lseek(plane.fd, 0, SEEK_END);
        added.size = end > 0 ? static_cast<std::size_t>(end) : 0;
        added.format_modifier = plane.modifier;
        return description->nb_objects++;
    };
    description->nb_layers = 1;
    AVDRMLayerDescriptor& layer = description->layers[0];
    layer.format = drmNv12;
    layer.nb_planes = 2;
    const std::array<const gpu2d::DmabufPlane*, 2> planes{
        &std::get<gpu2d::DmabufPlane>(picture.luma), &std::get<gpu2d::DmabufPlane>(picture.chroma)};
    for (std::size_t at = 0; at < planes.size(); ++at) {
        layer.planes[at].object_index = object(*planes.at(at));
        layer.planes[at].offset = static_cast<std::ptrdiff_t>(planes.at(at)->offset);
        layer.planes[at].pitch = static_cast<std::ptrdiff_t>(planes.at(at)->pitch);
    }
}

/// `surface`, an NV12 VA-API surface, exported as DMA-BUFs, which the export holds open; nothing
/// for another layout. Waits for what writes it (vaSyncSurface).
std::optional<gpu2d::ImportedYcbcr> exportSurface(const AVFrame& surface) {
    const auto* frames = reinterpret_cast<const AVHWFramesContext*>(surface.hw_frames_ctx->data);
    if (frames->sw_format != AV_PIX_FMT_NV12) {
        return std::nullopt;
    }
    Frame mapped{av_frame_alloc()};
    mapped->format = AV_PIX_FMT_DRM_PRIME;
    check(av_hwframe_map(mapped.get(), &surface, AV_HWFRAME_MAP_READ), "export a picture");
    const auto* drm = reinterpret_cast<const AVDRMFrameDescriptor*>(mapped->data[0]);
    std::vector<gpu2d::DmabufPlane> planes;
    for (int layer = 0; layer < drm->nb_layers; ++layer) {
        const AVDRMLayerDescriptor& described = drm->layers[layer];
        for (int plane = 0; plane < described.nb_planes; ++plane) {
            const AVDRMPlaneDescriptor& at = described.planes[plane];
            const AVDRMObjectDescriptor& object = drm->objects[at.object_index];
            planes.push_back(gpu2d::DmabufPlane{.fd = object.fd,
                                                .offset = static_cast<std::uint64_t>(at.offset),
                                                .pitch = static_cast<std::uint64_t>(at.pitch),
                                                .modifier = object.format_modifier});
        }
    }
    if (planes.size() != 2) {
        return std::nullopt;
    }
    return gpu2d::ImportedYcbcr{.luma = planes[0],
                                .chroma = planes[1],
                                .width = codedSide(surface.width),
                                .height = codedSide(surface.height),
                                .owner = std::shared_ptr<AVFrame>{mapped.release(), FrameFree{}}};
}

/// libavcodec's VA-API device: the first DRM render node a VA-API driver opens.
Buffer openDevice() {
    AVDictionary* options = nullptr;
    av_dict_set(&options, "connection_type", "drm", 0);
    AVBufferRef* device = nullptr;
    const int result = av_hwdevice_ctx_create(&device, AV_HWDEVICE_TYPE_VAAPI, nullptr, options, 0);
    av_dict_free(&options);
    check(result, "open the GPU");
    return Buffer{device};
}

/// What a codec is to libavcodec and VA-API.
struct CodecNames {
    VideoCodec codec;
    const char* encoder;
    const char* decoder;
    std::vector<VAProfile> profiles;
};

std::vector<CodecNames> codecNames() {
    return {
        {VideoCodec::Av1, "av1_vaapi", "av1", {VAProfileAV1Profile0}},
        {VideoCodec::Hevc, "hevc_vaapi", "hevc", {VAProfileHEVCMain}},
        {VideoCodec::H264,
         "h264_vaapi",
         "h264",
         {VAProfileH264High, VAProfileH264Main, VAProfileH264ConstrainedBaseline}},
    };
}

CodecNames namesOf(VideoCodec codec) {
    for (CodecNames names : codecNames()) {
        if (names.codec == codec) {
            return names;
        }
    }
    throw std::runtime_error{"VA-API does not code " + std::string{nameOf(codec)}};
}

/// The hardware codecs whose profiles the driver has `entrypoints` for, and libavcodec a coder.
VideoCodecs supported(const std::vector<VAEntrypoint>& entrypoints, bool encoding) {
    Buffer device;
    try {
        device = openDevice();
    } catch (const std::runtime_error& failure) {
        lucent::info("video", "no hardware video codec: {}", failure.what());
        return 0;
    }
    VADisplay display = reinterpret_cast<AVVAAPIDeviceContext*>(
                            reinterpret_cast<AVHWDeviceContext*>(device->data)->hwctx)
                            ->display;
    std::vector<VAProfile> profiles(static_cast<std::size_t>(vaMaxNumProfiles(display)));
    int profileCount = 0;
    if (vaQueryConfigProfiles(display, profiles.data(), &profileCount) != VA_STATUS_SUCCESS) {
        return 0;
    }
    profiles.resize(static_cast<std::size_t>(profileCount));
    const auto served = [&](VAProfile profile) {
        if (std::ranges::find(profiles, profile) == profiles.end()) {
            return false;
        }
        std::vector<VAEntrypoint> offered(static_cast<std::size_t>(vaMaxNumEntrypoints(display)));
        int count = 0;
        if (vaQueryConfigEntrypoints(display, profile, offered.data(), &count) !=
            VA_STATUS_SUCCESS) {
            return false;
        }
        offered.resize(static_cast<std::size_t>(count));
        return std::ranges::any_of(entrypoints, [&offered](VAEntrypoint entrypoint) {
            return std::ranges::find(offered, entrypoint) != offered.end();
        });
    };
    VideoCodecs codecs = 0;
    for (const CodecNames& names : codecNames()) {
        const bool coder = encoding ? avcodec_find_encoder_by_name(names.encoder) != nullptr
                                    : avcodec_find_decoder_by_name(names.decoder) != nullptr;
        if (coder && std::ranges::any_of(names.profiles, served)) {
            codecs |= codecBit(names.codec);
        }
    }
    return codecs;
}

class Encoder final : public VideoEncoder {
  public:
    explicit Encoder(VideoCodec codec)
        : names_{namesOf(codec)}, device_{openDevice()},
          encoder_{avcodec_find_encoder_by_name(names_.encoder)} {
        if (encoder_ == nullptr) {
            throw std::runtime_error{std::string{"libavcodec has no "} + names_.encoder};
        }
    }

    [[nodiscard]] bool takesPictures() const noexcept override {
        return true;
    }

    CodedFrame encodePicture(const gpu2d::ImportedYcbcr& picture, std::uint64_t bitsPerSecond,
                             bool key) override {
        const int width = codedSide(picture.width);
        const int height = codedSide(picture.height);
        key = fit(width, height, bitsPerSecond) || key;
        Frame prime{av_frame_alloc()};
        prime->format = AV_PIX_FMT_DRM_PRIME;
        prime->width = width;
        prime->height = height;
        describe(*prime, picture);
        Frame surface{av_frame_alloc()};
        surface->format = AV_PIX_FMT_VAAPI;
        surface->hw_frames_ctx = av_buffer_ref(context_->hw_frames_ctx);
        check(av_hwframe_map(surface.get(), prime.get(), AV_HWFRAME_MAP_READ),
              "take the stage's picture");
        return code(*surface, key);
    }

  private:
    /// Reopens the encoder for a new size, or a rate that moved by more than `reopenShare`; true
    /// when it did, the next frame then a key frame.
    bool fit(int width, int height, std::uint64_t bitsPerSecond) {
        const double change =
            std::abs(static_cast<double>(bitsPerSecond) - static_cast<double>(bitsPerSecond_)) /
            static_cast<double>(std::max<std::uint64_t>(bitsPerSecond_, 1));
        if (context_ && width == width_ && height == height_ && change <= reopenShare) {
            return false;
        }
        open(width, height, bitsPerSecond);
        return true;
    }

    /// Codes `surface`, a VA-API surface of the open encoder's size.
    CodedFrame code(AVFrame& surface, bool key) {
        surface.pts = pts_++;
        if (key) {
            surface.pict_type = AV_PICTURE_TYPE_I;
        }
        check(avcodec_send_frame(context_.get(), &surface), "code a picture");

        CodedFrame out;
        std::string data;
        Packet packet{av_packet_alloc()};
        for (;;) {
            const int got = avcodec_receive_packet(context_.get(), packet.get());
            if (got == AVERROR(EAGAIN)) {
                break;
            }
            check(got, "take a coded picture");
            data.append(reinterpret_cast<const char*>(packet->data),
                        static_cast<std::size_t>(packet->size));
            out.key =
                out.key || (static_cast<unsigned>(packet->flags) & unsigned{AV_PKT_FLAG_KEY}) != 0U;
            av_packet_unref(packet.get());
        }
        for (std::size_t at = 0; at < data.size(); at += videoPacketBytes) {
            out.packets.push_back(data.substr(at, videoPacketBytes));
        }
        return out;
    }

    void open(int width, int height, std::uint64_t bitsPerSecond) {
        context_.reset();
        Buffer frames{av_hwframe_ctx_alloc(device_.get())};
        auto* pool = reinterpret_cast<AVHWFramesContext*>(frames->data);
        pool->format = AV_PIX_FMT_VAAPI;
        pool->sw_format = AV_PIX_FMT_NV12;
        pool->width = width;
        pool->height = height;
        pool->initial_pool_size = 4;
        check(av_hwframe_ctx_init(frames.get()), "make surfaces");

        Context context{avcodec_alloc_context3(encoder_)};
        context->width = width;
        context->height = height;
        context->time_base = AVRational{1, videoFramesPerSecond};
        context->framerate = AVRational{videoFramesPerSecond, 1};
        context->pix_fmt = AV_PIX_FMT_VAAPI;
        context->sw_pix_fmt = AV_PIX_FMT_NV12;
        context->hw_frames_ctx = av_buffer_ref(frames.get());
        context->gop_size = keyFrameEvery;
        context->max_b_frames = 0;
        const auto rate = static_cast<std::int64_t>(bitsPerSecond);
        context->bit_rate = rate;
        context->rc_max_rate = rate;
        context->rc_buffer_size = static_cast<int>(rate / (videoFramesPerSecond / 2));
        context->color_range = AVCOL_RANGE_JPEG;
        context->colorspace = AVCOL_SPC_BT709;
        context->color_primaries = AVCOL_PRI_BT709;
        context->color_trc = AVCOL_TRC_BT709;
        av_opt_set(context->priv_data, "rc_mode", "CBR", 0);
        av_opt_set_int(context->priv_data, "async_depth", 1, 0);
        check(avcodec_open2(context.get(), encoder_, nullptr), "open its encoder");
        context_ = std::move(context);
        width_ = width;
        height_ = height;
        bitsPerSecond_ = bitsPerSecond;
        lucent::info("video", "coding {}x{} pictures with {} at {:.1f} Mbit/s", width, height,
                     names_.encoder, static_cast<double>(bitsPerSecond) / 1e6);
    }

    CodecNames names_;
    Buffer device_;
    const AVCodec* encoder_;
    Context context_;
    int width_{0};
    int height_{0};
    std::uint64_t bitsPerSecond_{0};
    std::int64_t pts_{0};
};

AVPixelFormat vaapiFormat(AVCodecContext* /*context*/, const AVPixelFormat* formats) {
    for (const AVPixelFormat* format = formats; *format != AV_PIX_FMT_NONE; ++format) {
        if (*format == AV_PIX_FMT_VAAPI) {
            return *format;
        }
    }
    return AV_PIX_FMT_NONE;
}

class Decoder final : public VideoDecoder {
  public:
    explicit Decoder(VideoCodec codec) : names_{namesOf(codec)}, device_{openDevice()} {
        const AVCodec* decoder = avcodec_find_decoder_by_name(names_.decoder);
        if (decoder == nullptr) {
            throw std::runtime_error{std::string{"libavcodec has no "} + names_.decoder +
                                     " decoder"};
        }
        context_.reset(avcodec_alloc_context3(decoder));
        context_->hw_device_ctx = av_buffer_ref(device_.get());
        context_->get_format = vaapiFormat;
        context_->thread_count = 1;
        context_->flags = static_cast<int>(static_cast<unsigned>(context_->flags) |
                                           unsigned{AV_CODEC_FLAG_LOW_DELAY});
        context_->extra_hw_frames = surfacesHeld;
        check(avcodec_open2(context_.get(), decoder, nullptr), "open its decoder");
        lucent::info("video", "decoding {} through VA-API", names_.decoder);
    }

    bool push(const wire::VideoPacket& packet) override {
        return frames_.push(packet);
    }

    bool decode(Picture& picture, PictureMemory memory) override {
        const std::string coded = frames_.coded();
        Packet packet{av_packet_alloc()};
        check(av_new_packet(packet.get(), static_cast<int>(coded.size())), "take a packet");
        std::memcpy(packet->data, coded.data(), coded.size());
        if (const int sent = avcodec_send_packet(context_.get(), packet.get()); sent < 0) {
            frames_.lost();
            check(sent, "decode a picture");
        }
        Frame surface{av_frame_alloc()};
        const int got = avcodec_receive_frame(context_.get(), surface.get());
        if (got == AVERROR(EAGAIN)) {
            return false;
        }
        if (got < 0) {
            frames_.lost();
            check(got, "decode a picture");
        }
        if (memory == PictureMemory::Gpu && exported(*surface, picture)) {
            return true;
        }
        Frame planes{av_frame_alloc()};
        planes->format = AV_PIX_FMT_NV12;
        check(av_hwframe_transfer_data(planes.get(), surface.get(), 0), "read a picture back");
        const int width = codedSide(planes->width);
        const int height = codedSide(planes->height);
        const auto lumaStride = static_cast<std::size_t>(planes->linesize[0]);
        const auto chromaStride = static_cast<std::size_t>(planes->linesize[1]);
        const std::span<const std::uint8_t> luma{planes->data[0],
                                                 lumaStride * static_cast<std::size_t>(height)};
        const std::span<const std::uint8_t> chroma{
            planes->data[1], chromaStride * static_cast<std::size_t>(height / 2)};
        picture.width = width;
        picture.height = height;
        picture.imported.reset();
        rgbaFromYcbcr(YcbcrPlanes{.luma = luma,
                                  .blue = chroma,
                                  .red = chroma.subspan(1),
                                  .width = width,
                                  .height = height,
                                  .lumaStride = lumaStride,
                                  .chromaStride = chromaStride,
                                  .chromaStep = 2},
                      picture.rgba);
        return true;
    }

    [[nodiscard]] bool intraOnly() const noexcept override {
        return false;
    }

    [[nodiscard]] std::string_view backend() const noexcept override {
        return "VA-API";
    }
    [[nodiscard]] bool awaitingKey() const noexcept override {
        return frames_.awaitingKey();
    }

  private:
    /// `surface` (NV12) as DMA-BUF planes in `picture`, the mapping keeping it out of the pool;
    /// false when the driver exports it otherwise, and the picture is read back instead.
    static bool exported(const AVFrame& surface, Picture& picture) {
        std::optional<gpu2d::ImportedYcbcr> planes = exportSurface(surface);
        if (!planes) {
            return false;
        }
        picture.width = planes->width;
        picture.height = planes->height;
        picture.rgba.clear();
        picture.imported = std::move(planes);
        return true;
    }

    CodecNames names_;
    Buffer device_;
    Context context_;
    PredictedFrames frames_;
};

} // namespace

VideoCodecs hardwareEncoders() {
    return supported({VAEntrypointEncSlice, VAEntrypointEncSliceLP}, true);
}

VideoCodecs hardwareDecoders() {
    return supported({VAEntrypointVLD}, false);
}

std::unique_ptr<VideoEncoder> openHardwareEncoder(VideoCodec codec) {
    return std::make_unique<Encoder>(codec);
}

std::unique_ptr<VideoDecoder> openHardwareDecoder(VideoCodec codec) {
    return std::make_unique<Decoder>(codec);
}

gpu2d::ImportedYcbcr uploadPicture(const CapturedFrame& frame) {
    const int width = codedSide(frame.width);
    const int height = codedSide(frame.height);
    const Buffer device = openDevice();
    Buffer frames{av_hwframe_ctx_alloc(device.get())};
    auto* pool = reinterpret_cast<AVHWFramesContext*>(frames->data);
    pool->format = AV_PIX_FMT_VAAPI;
    pool->sw_format = AV_PIX_FMT_NV12;
    pool->width = width;
    pool->height = height;
    check(av_hwframe_ctx_init(frames.get()), "make a surface");
    Frame software{av_frame_alloc()};
    software->format = AV_PIX_FMT_NV12;
    software->width = width;
    software->height = height;
    software->data[0] = const_cast<std::uint8_t*>(frame.luma.data());
    software->data[1] = const_cast<std::uint8_t*>(frame.chroma.data());
    software->linesize[0] = static_cast<int>(frame.stride);
    software->linesize[1] = static_cast<int>(frame.stride);
    Frame surface{av_frame_alloc()};
    check(av_hwframe_get_buffer(frames.get(), surface.get(), 0), "take a surface");
    check(av_hwframe_transfer_data(surface.get(), software.get(), 0), "upload a picture");
    // The export holds the surface, and through it its pool and device.
    std::optional<gpu2d::ImportedYcbcr> picture = exportSurface(*surface);
    if (!picture) {
        throw std::runtime_error{"VA-API exports its surfaces in a layout this cannot read"};
    }
    return std::move(*picture);
}

} // namespace opensu::stream::backend
