#include "stage_capture.hpp"

#include <linux/dma-buf.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <pipewire/pipewire.h>
#include <spa/param/buffers.h>
#include <spa/param/video/format-utils.h>
#include <spa/pod/builder.h>
#include <spa/utils/result.h>

#include "lucent/log.h"
#include "pipewire_session.hpp"
#include "stream_wire.hpp"

namespace opensu::stream {
namespace {

/// The openSU fork's key for a size of the consumer's own shape, scaled down to the output's.
constexpr std::uint32_t exactSizeKey = 0x70002;
/// DRM_FORMAT_MOD_LINEAR: Gamescope exports its NV12 frames linear, as one plane.
constexpr std::int64_t linearModifier = 0;

/// A buffer handed out, and which of the stream's buffers it was: a renegotiation frees the
/// stream's buffers and may make new ones at the same addresses.
struct Handed {
    pw_buffer* buffer{};
    std::uint64_t serial{0};
};

/// The frames handed out and let go again, which the link gives back to Gamescope on its loop's
/// thread. Shared with the frames' owners, which may outlive the link.
class Returns {
  public:
    Returns(pw_loop* loop, spa_source* wake) : loop_{loop}, wake_{wake} {
    }

    /// From any thread: `handed` is free again.
    void give(Handed handed) {
        const std::scoped_lock lock{mutex_};
        if (wake_ == nullptr) {
            return;
        }
        given_.push_back(handed);
        pw_loop_signal_event(loop_, wake_);
    }

    /// The buffers given since the last call.
    [[nodiscard]] std::vector<Handed> take() {
        const std::scoped_lock lock{mutex_};
        return std::exchange(given_, {});
    }

    /// The link they belong to is gone: what is given later is dropped.
    void close() {
        const std::scoped_lock lock{mutex_};
        wake_ = nullptr;
        given_.clear();
    }

  private:
    std::mutex mutex_;
    pw_loop* loop_;
    spa_source* wake_;
    std::vector<Handed> given_;
};

/// One of Gamescope's buffers mapped for the CPU, for as long as the link has it. Gamescope's
/// buffers are host-visible, cached memory it does not mark mappable, so PipeWire leaves them
/// unmapped. It is synced for reading only while a subscriber reads planes
/// (`StageLink::readsPlanes`): the shell's own picture samples the DMA-BUF on the GPU.
class Mapping {
  public:
    explicit Mapping(const spa_data& plane)
        : fd_{static_cast<int>(plane.fd)}, size_{plane.maxsize} {
        void* at = ::mmap(nullptr, size_, PROT_READ, MAP_SHARED, fd_, 0);
        if (at == MAP_FAILED) {
            throw std::system_error{errno, std::generic_category(),
                                    "cannot map Gamescope's buffer for the CPU"};
        }
        bytes_ = static_cast<const std::uint8_t*>(at);
    }
    ~Mapping() {
        ::munmap(const_cast<std::uint8_t*>(bytes_), size_);
    }
    Mapping(const Mapping&) = delete;
    Mapping& operator=(const Mapping&) = delete;
    Mapping(Mapping&&) = delete;
    Mapping& operator=(Mapping&&) = delete;

    [[nodiscard]] std::span<const std::uint8_t> bytes() const noexcept {
        return {bytes_, size_};
    }

    /// Brackets the CPU's reads, so it sees what the GPU wrote.
    void beginRead() const noexcept {
        sync(DMA_BUF_SYNC_START | DMA_BUF_SYNC_READ);
    }
    void endRead() const noexcept {
        sync(DMA_BUF_SYNC_END | DMA_BUF_SYNC_READ);
    }

  private:
    void sync(std::uint64_t flags) const noexcept {
        dma_buf_sync sync{.flags = flags};
        while (::ioctl(fd_, DMA_BUF_IOCTL_SYNC, &sync) < 0 && (errno == EINTR || errno == EAGAIN)) {
        }
    }

    int fd_;
    std::size_t size_;
    const std::uint8_t* bytes_{};
};

/// The process at the other end of the Unix socket `path`.
pid_t peerOf(const std::filesystem::path& path) {
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    const std::string name = path.string();
    if (name.size() >= sizeof(address.sun_path)) {
        throw std::runtime_error{"Gamescope's socket path is too long: " + name};
    }
    std::memcpy(address.sun_path, name.c_str(), name.size() + 1);
    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        throw std::system_error{errno, std::generic_category(), "socket"};
    }
    ucred peer{};
    socklen_t size = sizeof(peer);
    const bool known =
        ::connect(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0 &&
        ::getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &size) == 0;
    const int failure = errno;
    ::close(fd);
    if (!known) {
        throw std::runtime_error{"cannot reach Gamescope at " + name + ": " +
                                 std::generic_category().message(failure)};
    }
    return peer.pid;
}

/// `key` in `props`, or empty.
std::string_view property(const spa_dict* props, const char* key) {
    const char* value = props != nullptr ? spa_dict_lookup(props, key) : nullptr;
    return value != nullptr ? std::string_view{value} : std::string_view{};
}

std::optional<std::uint64_t> number(std::string_view text) {
    if (text.empty()) {
        return std::nullopt;
    }
    std::uint64_t value = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        value = value * 10 + static_cast<std::uint64_t>(c - '0');
    }
    return value;
}

class PipeWireStageLink final : public StageLink {
  public:
    PipeWireStageLink(const std::filesystem::path& gamescopeSocket, Hand hand)
        : hand_{std::move(hand)}, gamescope_{peerOf(gamescopeSocket)}, session_{"opensu-capture"} {
        const PipeWireSession::Lock lock{session_};
        try {
            connect(lock);
        } catch (...) {
            drop();
            throw;
        }
    }

    ~PipeWireStageLink() override {
        const PipeWireSession::Lock lock{session_};
        lucent::info("capture",
                     "took {} frames from Gamescope, {} of them marked corrupted and dropped",
                     sent_, corrupted_);
        drop();
    }
    PipeWireStageLink(const PipeWireStageLink&) = delete;
    PipeWireStageLink& operator=(const PipeWireStageLink&) = delete;
    PipeWireStageLink(PipeWireStageLink&&) = delete;
    PipeWireStageLink& operator=(PipeWireStageLink&&) = delete;

    void ask(PictureSize size) override {
        const PipeWireSession::Lock lock{session_};
        if (size == requested_) {
            return;
        }
        requested_ = size;
        lucent::info("capture", "asking Gamescope for {}x{}", size.width, size.height);
        std::array<std::uint8_t, 1024> buffer{};
        std::array<const spa_pod*, 1> params{enumFormat(buffer)};
        // A new EnumFormat on the one link renegotiates it, Gamescope's Format with it.
        if (const int failed = pw_stream_update_params(stream_, params.data(), params.size());
            failed < 0) {
            throw std::runtime_error{std::string{"cannot ask Gamescope for a new size: "} +
                                     spa_strerror(failed)};
        }
    }

  private:
    struct Node {
        std::uint32_t client{0};
        std::string serial;
    };

    /// Lists PipeWire's objects, finds Gamescope's screen among them and connects to it.
    void connect(const PipeWireSession::Lock& lock) {
        wake_ = pw_loop_add_event(loop(), &PipeWireStageLink::onReturned, this);
        if (wake_ == nullptr) {
            throw std::runtime_error{"cannot make a PipeWire event for returned frames"};
        }
        returns_ = std::make_shared<Returns>(loop(), wake_);
        registry_ = pw_core_get_registry(session_.core(), PW_VERSION_REGISTRY, 0);
        pw_registry_add_listener(registry_, &registryListener_, &registryEvents, this);
        session_.settle(lock);
        openStream(gamescopeNode(gamescope_));
    }

    /// The serial of the video source Gamescope's process `gamescope` publishes.
    [[nodiscard]] std::string gamescopeNode(pid_t gamescope) const {
        for (const auto& [id, node] : nodes_) {
            const auto client = clients_.find(node.client);
            if (client != clients_.end() && client->second == gamescope) {
                lucent::info("capture", "Gamescope {} streams on PipeWire node {}", gamescope, id);
                return node.serial;
            }
        }
        throw std::runtime_error{"Gamescope (process " + std::to_string(gamescope) +
                                 ") offers no screen on PipeWire"};
    }

    void openStream(const std::string& serial) {
        pw_properties* props = pw_properties_new(PW_KEY_MEDIA_TYPE, "Video", PW_KEY_MEDIA_CATEGORY,
                                                 "Capture", PW_KEY_MEDIA_ROLE, "Screen",
                                                 PW_KEY_TARGET_OBJECT, serial.c_str(), nullptr);
        stream_ = pw_stream_new(session_.core(), OPENSU_DISPLAY_NAME " stage", props);
        if (stream_ == nullptr) {
            throw std::runtime_error{"cannot make a PipeWire stream"};
        }
        pw_stream_add_listener(stream_, &streamListener_, &streamEvents, this);
        std::array<std::uint8_t, 1024> buffer{};
        std::array<const spa_pod*, 1> params{enumFormat(buffer)};
        PipeWireSession::connectInput(stream_, params, "cannot connect to Gamescope's stream");
    }

    /// The formats taken: Gamescope's NV12 left in its DMA-BUFs, of `requested_`'s shape when
    /// one is asked, built in `buffer`.
    [[nodiscard]] const spa_pod* enumFormat(std::span<std::uint8_t> buffer) const {
        spa_pod_builder builder{};
        spa_pod_builder_init(&builder, buffer.data(), static_cast<std::uint32_t>(buffer.size()));
        spa_pod_frame object{};
        spa_pod_builder_push_object(&builder, &object, SPA_TYPE_OBJECT_Format,
                                    SPA_PARAM_EnumFormat);
        const auto id = [&builder](std::uint32_t key, std::uint32_t value) {
            spa_pod_builder_prop(&builder, key, 0);
            spa_pod_builder_id(&builder, value);
        };
        id(SPA_FORMAT_mediaType, SPA_MEDIA_TYPE_video);
        id(SPA_FORMAT_mediaSubtype, SPA_MEDIA_SUBTYPE_raw);
        id(SPA_FORMAT_VIDEO_format, SPA_VIDEO_FORMAT_NV12);
        // A modifier makes Gamescope hand out its own DMA-BUFs rather than copy into memory.
        spa_pod_builder_prop(&builder, SPA_FORMAT_VIDEO_modifier, SPA_POD_PROP_FLAG_MANDATORY);
        spa_pod_builder_long(&builder, linearModifier);
        // Any size and rate Gamescope gives: the range's default, then its ends.
        spa_pod_frame choice{};
        spa_pod_builder_prop(&builder, SPA_FORMAT_VIDEO_size, 0);
        spa_pod_builder_push_choice(&builder, &choice, SPA_CHOICE_Range, 0);
        spa_pod_builder_rectangle(&builder, 1280, 720);
        spa_pod_builder_rectangle(&builder, 2, 2);
        spa_pod_builder_rectangle(&builder, 8192, 8192);
        spa_pod_builder_pop(&builder, &choice);
        spa_pod_builder_prop(&builder, SPA_FORMAT_VIDEO_framerate, 0);
        spa_pod_builder_push_choice(&builder, &choice, SPA_CHOICE_Range, 0);
        spa_pod_builder_fraction(&builder, 0, 1);
        spa_pod_builder_fraction(&builder, 0, 1);
        spa_pod_builder_fraction(&builder, 1000, 1);
        spa_pod_builder_pop(&builder, &choice);
        if (requested_.width > 0 && requested_.height > 0) {
            spa_pod_builder_prop(&builder, exactSizeKey, 0);
            spa_pod_builder_rectangle(&builder, static_cast<std::uint32_t>(requested_.width),
                                      static_cast<std::uint32_t>(requested_.height));
        }
        id(SPA_FORMAT_VIDEO_colorMatrix, SPA_VIDEO_COLOR_MATRIX_BT709);
        id(SPA_FORMAT_VIDEO_colorRange, SPA_VIDEO_COLOR_RANGE_0_255);
        return static_cast<const spa_pod*>(spa_pod_builder_pop(&builder, &object));
    }

    [[nodiscard]] pw_loop* loop() const noexcept {
        return pw_thread_loop_get_loop(session_.loop());
    }

    /// Lets go of the stream and the registry; under the loop's lock.
    void drop() noexcept {
        if (returns_) {
            returns_->close();
        }
        if (wake_ != nullptr) {
            pw_loop_destroy_source(loop(), wake_);
            wake_ = nullptr;
        }
        if (stream_ != nullptr) {
            pw_stream_destroy(stream_);
            stream_ = nullptr;
        }
        if (registry_ != nullptr) {
            pw_proxy_destroy(reinterpret_cast<pw_proxy*>(registry_));
            registry_ = nullptr;
        }
    }

    static void onGlobal(void* data, std::uint32_t id, std::uint32_t /*permissions*/,
                         const char* type, std::uint32_t /*version*/, const spa_dict* props) {
        auto& self = *static_cast<PipeWireStageLink*>(data);
        const std::string_view kind{type};
        if (kind == PW_TYPE_INTERFACE_Client) {
            if (const std::optional<std::uint64_t> pid = number(property(props, PW_KEY_SEC_PID))) {
                self.clients_[id] = static_cast<pid_t>(*pid);
            }
        } else if (kind == PW_TYPE_INTERFACE_Node &&
                   property(props, PW_KEY_MEDIA_CLASS) == "Video/Source") {
            const std::optional<std::uint64_t> client = number(property(props, PW_KEY_CLIENT_ID));
            const std::string_view serial = property(props, PW_KEY_OBJECT_SERIAL);
            if (client && !serial.empty()) {
                self.nodes_[id] = Node{.client = static_cast<std::uint32_t>(*client),
                                       .serial = std::string{serial}};
            }
        }
    }

    static void onParamChanged(void* data, std::uint32_t id, const spa_pod* param) {
        auto& self = *static_cast<PipeWireStageLink*>(data);
        if (param == nullptr || id != SPA_PARAM_Format) {
            return;
        }
        spa_video_info_raw format{};
        if (spa_format_video_raw_parse(param, &format) < 0) {
            lucent::warn("capture", "Gamescope's stream has a format this cannot read");
            return;
        }
        self.format_ = format;
        lucent::info("capture", "Gamescope streams {}x{} NV12 (matrix {}, range {})",
                     format.size.width, format.size.height, static_cast<int>(format.color_matrix),
                     static_cast<int>(format.color_range));
        std::array<std::uint8_t, 256> buffer{};
        spa_pod_builder builder{};
        spa_pod_builder_init(&builder, buffer.data(), buffer.size());
        spa_pod_frame object{};
        spa_pod_builder_push_object(&builder, &object, SPA_TYPE_OBJECT_ParamBuffers,
                                    SPA_PARAM_Buffers);
        spa_pod_builder_prop(&builder, SPA_PARAM_BUFFERS_dataType, 0);
        spa_pod_builder_int(&builder, static_cast<int>(1U << SPA_DATA_DmaBuf));
        std::array<const spa_pod*, 1> params{
            static_cast<const spa_pod*>(spa_pod_builder_pop(&builder, &object))};
        pw_stream_update_params(self.stream_, params.data(), params.size());
    }

    static void onStateChanged(void* /*data*/, pw_stream_state /*old*/, pw_stream_state state,
                               const char* error) {
        lucent::info("capture", "Gamescope's stream is {}{}{}", pw_stream_state_as_string(state),
                     error != nullptr ? ": " : "", error != nullptr ? error : "");
    }

    /// Maps each new buffer for the CPU once, for as long as the link has it.
    static void onAddBuffer(void* data, pw_buffer* buffer) {
        auto& self = *static_cast<PipeWireStageLink*>(data);
        self.live_[buffer] = ++self.added_;
        const spa_buffer& frame = *buffer->buffer;
        if (frame.n_datas < 1 || frame.datas[0].type != SPA_DATA_DmaBuf) {
            return;
        }
        try {
            buffer->user_data = new Mapping{frame.datas[0]};
        } catch (const std::system_error& failure) {
            if (!self.mappingRefused_) {
                lucent::warn("capture", "{}: remote play gets no frames", failure.what());
                self.mappingRefused_ = true;
            }
        }
    }

    static void onRemoveBuffer(void* data, pw_buffer* buffer) {
        auto& self = *static_cast<PipeWireStageLink*>(data);
        self.live_.erase(buffer);
        delete static_cast<Mapping*>(std::exchange(buffer->user_data, nullptr));
    }

    static void onProcess(void* data) {
        auto& self = *static_cast<PipeWireStageLink*>(data);
        // Only the newest frame is wanted; older queued ones go straight back.
        pw_buffer* newest = nullptr;
        while (pw_buffer* next = pw_stream_dequeue_buffer(self.stream_)) {
            if (newest != nullptr) {
                pw_stream_queue_buffer(self.stream_, newest);
            }
            newest = next;
        }
        if (newest != nullptr) {
            self.handOver(newest);
        }
    }

    /// Hands `buffer`'s frame to the subscribers; it goes back to Gamescope once all of them let
    /// go of it.
    void handOver(pw_buffer* buffer) {
        const std::uint64_t capturedUs = wire::nowMicros();
        const spa_buffer& frame = *buffer->buffer;
        const spa_data* plane = frame.n_datas >= 1 ? &frame.datas[0] : nullptr;
        ++sent_;
        corrupted_ += plane != nullptr && plane->chunk != nullptr &&
                              (static_cast<std::uint32_t>(plane->chunk->flags) &
                               std::uint32_t{SPA_CHUNK_FLAG_CORRUPTED}) != 0U
                          ? 1
                          : 0;
        if (plane == nullptr || plane->type != SPA_DATA_DmaBuf || plane->chunk == nullptr ||
            (static_cast<std::uint32_t>(plane->chunk->flags) &
             std::uint32_t{SPA_CHUNK_FLAG_CORRUPTED}) != 0U ||
            plane->chunk->stride <= 0 || format_.size.width < 2 || format_.size.height < 2) {
            pw_stream_queue_buffer(stream_, buffer);
            return;
        }
        const auto stride = static_cast<std::size_t>(plane->chunk->stride);
        const std::size_t offset = plane->chunk->offset;
        const auto width = static_cast<int>(format_.size.width);
        const auto height = static_cast<int>(format_.size.height);
        const std::size_t lumaBytes = stride * static_cast<std::size_t>(height);
        const std::size_t chromaBytes = stride * static_cast<std::size_t>((height + 1) / 2);
        const gpu2d::DmabufPlane luma{.fd = static_cast<int>(plane->fd),
                                      .offset = offset,
                                      .pitch = stride,
                                      .modifier = static_cast<std::uint64_t>(linearModifier)};
        gpu2d::DmabufPlane chroma = luma;
        // One linear plane: the chroma rows follow the luma rows at the same pitch.
        chroma.offset = offset + lumaBytes;
        std::shared_ptr<Returns> returns = returns_;
        const Handed handedOut{.buffer = buffer, .serial = live_.at(buffer)};
        StageFrame handed{
            .picture =
                gpu2d::DmabufYcbcr{
                    .luma = luma,
                    .chroma = chroma,
                    .width = width,
                    .height = height,
                    .owner = std::shared_ptr<pw_buffer>{buffer,
                                                        [returns, handedOut](pw_buffer* /*held*/) {
                                                            returns->give(handedOut);
                                                        }}},
            .planes = CapturedFrame{.width = width,
                                    .height = height,
                                    .stride = stride,
                                    .luma = {},
                                    .chroma = {},
                                    .capturedUs = capturedUs}};
        const auto* mapping = static_cast<const Mapping*>(buffer->user_data);
        const bool readable = readsPlanes() && mapping != nullptr &&
                              stride >= static_cast<std::size_t>(width) &&
                              offset + lumaBytes + chromaBytes <= mapping->bytes().size();
        if (readable) {
            const std::span<const std::uint8_t> bytes = mapping->bytes().subspan(offset);
            handed.planes.luma = bytes.first(lumaBytes);
            handed.planes.chroma = bytes.subspan(lumaBytes, chromaBytes);
            mapping->beginRead();
        }
        hand_(handed);
        if (readable) {
            mapping->endRead();
        }
    }

    /// On the loop's thread: the buffers the subscribers let go of go back to Gamescope, those
    /// the stream still has; one a renegotiation freed while it was held is gone with it.
    static void onReturned(void* data, std::uint64_t /*count*/) {
        auto& self = *static_cast<PipeWireStageLink*>(data);
        for (const Handed& handed : self.returns_->take()) {
            const auto live = self.live_.find(handed.buffer);
            if (live != self.live_.end() && live->second == handed.serial) {
                pw_stream_queue_buffer(self.stream_, handed.buffer);
            }
        }
    }

    static constexpr pw_registry_events registryEvents{
        .version = PW_VERSION_REGISTRY_EVENTS,
        .global = &PipeWireStageLink::onGlobal,
        .global_remove = nullptr,
    };
    static constexpr pw_stream_events streamEvents{
        .version = PW_VERSION_STREAM_EVENTS,
        .destroy = nullptr,
        .state_changed = &PipeWireStageLink::onStateChanged,
        .control_info = nullptr,
        .io_changed = nullptr,
        .param_changed = &PipeWireStageLink::onParamChanged,
        .add_buffer = &PipeWireStageLink::onAddBuffer,
        .remove_buffer = &PipeWireStageLink::onRemoveBuffer,
        .process = &PipeWireStageLink::onProcess,
        .drained = nullptr,
        .command = nullptr,
        .trigger_done = nullptr,
    };

    Hand hand_;
    pid_t gamescope_;
    PipeWireSession session_;
    pw_registry* registry_{};
    pw_stream* stream_{};
    spa_hook registryListener_{};
    spa_hook streamListener_{};
    /// What the registry listed: each client's process, and the video sources by node id.
    std::map<std::uint32_t, pid_t> clients_;
    std::map<std::uint32_t, Node> nodes_;
    spa_video_info_raw format_{};
    /// The size asked of Gamescope; 0 by 0 for its screen's.
    PictureSize requested_;
    /// A buffer could not be mapped for the CPU, which was said once.
    bool mappingRefused_{false};
    /// Wakes the loop when a frame is let go of, and what was.
    spa_source* wake_{};
    std::shared_ptr<Returns> returns_;
    /// The stream's buffers now, on the loop's thread, each with the serial it was added under.
    std::map<pw_buffer*, std::uint64_t> live_;
    std::uint64_t added_{0};
    /// The frames Gamescope sent while linked, and those it marked corrupted.
    std::uint64_t sent_{0};
    std::uint64_t corrupted_{0};
};

} // namespace

std::string StageLink::missing() {
    return {};
}

std::unique_ptr<StageLink> StageLink::open(const std::filesystem::path& gamescopeSocket,
                                           Hand hand) {
    return std::make_unique<PipeWireStageLink>(gamescopeSocket, std::move(hand));
}

} // namespace opensu::stream
