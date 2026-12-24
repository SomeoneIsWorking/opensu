#include "stage_capture.hpp"

#include <fcntl.h>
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
#include <variant>
#include <vector>

#include <pipewire/pipewire.h>
#include <spa/param/buffers.h>
#include <spa/param/video/format-utils.h>
#include <spa/pod/builder.h>
#include <spa/utils/result.h>

#include "launch/descriptor.hpp"
#include "lucent/log.h"
#include "pipewire_session.hpp"
#include "stream_wire.hpp"

namespace opensu::stream {
namespace {

/// The openSU fork's key for a size of the consumer's own shape, scaled down to the output's.
constexpr std::uint32_t exactSizeKey = 0x70002;
/// DRM_FORMAT_MOD_LINEAR: Gamescope exports its NV12 frames linear, as one plane.
constexpr std::int64_t linearModifier = 0;
/// The capture buffers asked of Gamescope: the most its stream offers.
constexpr int captureBuffers = 8;

/// A buffer handed out, and which of the stream's buffers it was: a renegotiation frees the
/// stream's buffers and may make new ones at the same addresses.
struct Handed {
    pw_buffer* buffer{};
    std::uint64_t serial{0};
};

/// One of the stream's buffers: the serial it was added under, and its DMA-BUF on a descriptor the
/// frames handed out share, as PipeWire closes its own when a renegotiation frees the buffer.
struct Live {
    std::uint64_t serial{0};
    std::shared_ptr<const launch::Descriptor> memory;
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
        // Another Gamescope's screen is never taken for this one's.
        pw_properties* props = pw_properties_new(
            PW_KEY_MEDIA_TYPE, "Video", PW_KEY_MEDIA_CATEGORY, "Capture", PW_KEY_MEDIA_ROLE,
            "Screen", PW_KEY_TARGET_OBJECT, serial.c_str(), "node.dont-fallback", "true",
            "node.dont-move", "true", "node.linger", "true", nullptr);
        stream_ = pw_stream_new(session_.core(), OPENSU_DISPLAY_NAME " stage", props);
        if (stream_ == nullptr) {
            throw std::runtime_error{"cannot make a PipeWire stream"};
        }
        pw_stream_add_listener(stream_, &streamListener_, &streamEvents, this);
        std::array<std::uint8_t, 1024> buffer{};
        std::array<const spa_pod*, 1> params{enumFormat(buffer)};
        PipeWireSession::connectInput(stream_, params, "cannot connect to Gamescope's stream",
                                      PipeWireSession::Processing::Loop);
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
        // Every frame a subscriber holds (the window's queued and shown ones, remote play's held
        // and last sent) keeps one of Gamescope's buffers, and Gamescope captures only into a free
        // one: as many as it allows, so a window drawn slowly never slows the capture.
        // Built with the builder's functions: its object macro is a GNU statement expression.
        spa_pod_frame object{};
        spa_pod_builder_push_object(&builder, &object, SPA_TYPE_OBJECT_ParamBuffers,
                                    SPA_PARAM_Buffers);
        spa_pod_builder_add(&builder, SPA_PARAM_BUFFERS_buffers, SPA_POD_Int(captureBuffers),
                            SPA_PARAM_BUFFERS_dataType,
                            SPA_POD_Int(static_cast<int>(1U << SPA_DATA_DmaBuf)), 0);
        std::array<const spa_pod*, 1> params{
            static_cast<const spa_pod*>(spa_pod_builder_pop(&builder, &object))};
        pw_stream_update_params(self.stream_, params.data(), params.size());
    }

    static void onStateChanged(void* data, pw_stream_state /*old*/, pw_stream_state state,
                               const char* error) {
        const auto& self = *static_cast<PipeWireStageLink*>(data);
        lucent::info("capture", "Gamescope's stream is {}{}{}", pw_stream_state_as_string(state),
                     error != nullptr ? ": " : "", error != nullptr ? error : "");
        if (state == PW_STREAM_STATE_STREAMING) {
            lucent::info("capture", "Gamescope gives {} capture buffers", self.live_.size());
        }
    }

    static void onAddBuffer(void* data, pw_buffer* buffer) {
        auto& self = *static_cast<PipeWireStageLink*>(data);
        const spa_buffer& memory = *buffer->buffer;
        const int fd = memory.n_datas >= 1 && memory.datas[0].type == SPA_DATA_DmaBuf
                           ? ::fcntl(static_cast<int>(memory.datas[0].fd), F_DUPFD_CLOEXEC, 0)
                           : -1;
        self.live_[buffer] =
            Live{.serial = ++self.added_, .memory = std::make_shared<launch::Descriptor>(fd)};
    }

    static void onRemoveBuffer(void* data, pw_buffer* buffer) {
        auto& self = *static_cast<PipeWireStageLink*>(data);
        self.live_.erase(buffer);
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
        const Live& live = live_.at(buffer);
        ++sent_;
        corrupted_ += plane != nullptr && plane->chunk != nullptr &&
                              (static_cast<std::uint32_t>(plane->chunk->flags) &
                               std::uint32_t{SPA_CHUNK_FLAG_CORRUPTED}) != 0U
                          ? 1
                          : 0;
        if (plane == nullptr || plane->type != SPA_DATA_DmaBuf || plane->chunk == nullptr ||
            (static_cast<std::uint32_t>(plane->chunk->flags) &
             std::uint32_t{SPA_CHUNK_FLAG_CORRUPTED}) != 0U ||
            plane->chunk->stride <= 0 || format_.size.width < 2 || format_.size.height < 2 ||
            live.memory->get() < 0) {
            pw_stream_queue_buffer(stream_, buffer);
            return;
        }
        const auto stride = static_cast<std::size_t>(plane->chunk->stride);
        const std::size_t offset = plane->chunk->offset;
        const auto width = static_cast<int>(format_.size.width);
        const auto height = static_cast<int>(format_.size.height);
        const gpu2d::DmabufPlane luma{.fd = live.memory->get(),
                                      .offset = offset,
                                      .pitch = stride,
                                      .modifier = static_cast<std::uint64_t>(linearModifier)};
        gpu2d::DmabufPlane chroma = luma;
        // One linear plane: the chroma rows follow the luma rows at the same pitch.
        chroma.offset = offset + stride * static_cast<std::size_t>(height);
        std::shared_ptr<Returns> returns = returns_;
        const Handed handedOut{.buffer = buffer, .serial = live.serial};
        hand_(StageFrame{
            .picture =
                gpu2d::ImportedYcbcr{
                    .luma = luma,
                    .chroma = chroma,
                    .width = width,
                    .height = height,
                    .owner = std::shared_ptr<pw_buffer>{buffer,
                                                        [returns, handedOut, memory = live.memory](
                                                            pw_buffer* /*held*/) {
                                                            returns->give(handedOut);
                                                        }}},
            .capturedUs = capturedUs});
    }

    /// On the loop's thread: the buffers the subscribers let go of go back to Gamescope, those
    /// the stream still has; one a renegotiation freed while it was held is gone with it.
    static void onReturned(void* data, std::uint64_t /*count*/) {
        auto& self = *static_cast<PipeWireStageLink*>(data);
        for (const Handed& handed : self.returns_->take()) {
            const auto live = self.live_.find(handed.buffer);
            if (live != self.live_.end() && live->second.serial == handed.serial) {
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
    /// Wakes the loop when a frame is let go of, and what was.
    spa_source* wake_{};
    std::shared_ptr<Returns> returns_;
    /// The stream's buffers now, on the loop's thread.
    std::map<pw_buffer*, Live> live_;
    std::uint64_t added_{0};
    /// The frames Gamescope sent while linked, and those it marked corrupted.
    std::uint64_t sent_{0};
    std::uint64_t corrupted_{0};
};

} // namespace

std::optional<gpu2d::ImportedYcbcr> keepStagePicture(const gpu2d::ImportedYcbcr& picture) {
    /// The duplicated descriptors, closed with the last copy.
    struct Kept {
        Kept() = default;
        Kept(const Kept&) = delete;
        Kept& operator=(const Kept&) = delete;
        Kept(Kept&&) = delete;
        Kept& operator=(Kept&&) = delete;
        ~Kept() {
            for (const int fd : fds) {
                ::close(fd);
            }
        }
        std::vector<int> fds;
    };
    auto kept = std::make_shared<Kept>();
    const auto own = [&kept](int fd) {
        const int copy = ::fcntl(fd, F_DUPFD_CLOEXEC, 0);
        if (copy >= 0) {
            kept->fds.push_back(copy);
        }
        return copy;
    };
    auto luma = std::get<gpu2d::DmabufPlane>(picture.luma);
    auto chroma = std::get<gpu2d::DmabufPlane>(picture.chroma);
    const bool shared = chroma.fd == luma.fd;
    luma.fd = own(luma.fd);
    chroma.fd = shared ? luma.fd : own(chroma.fd);
    if (luma.fd < 0 || chroma.fd < 0) {
        return std::nullopt;
    }
    gpu2d::ImportedYcbcr out = picture;
    out.luma = luma;
    out.chroma = chroma;
    out.owner = std::move(kept);
    return out;
}

bool readStagePicture(const gpu2d::ImportedYcbcr& picture,
                      const std::function<void(const CapturedFrame&)>& read) {
    const auto& luma = std::get<gpu2d::DmabufPlane>(picture.luma);
    const auto& chroma = std::get<gpu2d::DmabufPlane>(picture.chroma);
    const int fd = luma.fd;
    const std::uint64_t stride = luma.pitch;
    const auto height = static_cast<std::uint64_t>(picture.height);
    if (fd < 0 || chroma.fd != fd || chroma.pitch != stride ||
        luma.modifier != static_cast<std::uint64_t>(linearModifier) ||
        chroma.modifier != luma.modifier || stride < static_cast<std::uint64_t>(picture.width)) {
        return false;
    }
    const off_t end = ::lseek(fd, 0, SEEK_END);
    const std::uint64_t lumaBytes = stride * height;
    const std::uint64_t chromaBytes = stride * ((height + 1) / 2);
    if (end <= 0 || luma.offset + lumaBytes > static_cast<std::uint64_t>(end) ||
        chroma.offset + chromaBytes > static_cast<std::uint64_t>(end)) {
        return false;
    }
    const auto size = static_cast<std::size_t>(end);
    void* at = ::mmap(nullptr, size, PROT_READ, MAP_SHARED, fd, 0);
    if (at == MAP_FAILED) {
        return false;
    }
    const auto sync = [fd](std::uint64_t flags) {
        dma_buf_sync bracket{.flags = flags};
        while (::ioctl(fd, DMA_BUF_IOCTL_SYNC, &bracket) < 0 &&
               (errno == EINTR || errno == EAGAIN)) {
        }
    };
    const auto release = [&sync, at, size] {
        sync(DMA_BUF_SYNC_END | DMA_BUF_SYNC_READ);
        ::munmap(at, size);
    };
    sync(DMA_BUF_SYNC_START | DMA_BUF_SYNC_READ);
    const std::span<const std::uint8_t> bytes{static_cast<const std::uint8_t*>(at), size};
    try {
        read(CapturedFrame{.width = picture.width,
                           .height = picture.height,
                           .stride = static_cast<std::size_t>(stride),
                           .luma = bytes.subspan(luma.offset, lumaBytes),
                           .chroma = bytes.subspan(chroma.offset, chromaBytes),
                           .capturedUs = 0});
    } catch (...) {
        release();
        throw;
    }
    release();
    return true;
}

std::string StageLink::missing() {
    return {};
}

std::unique_ptr<StageLink> StageLink::open(const std::filesystem::path& gamescopeSocket,
                                           Hand hand) {
    return std::make_unique<PipeWireStageLink>(gamescopeSocket, std::move(hand));
}

} // namespace opensu::stream
