#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include <pipewire/extensions/metadata.h>
#include <spa/param/audio/raw-utils.h>
#include <spa/utils/ringbuffer.h>

#include "game_sound.hpp"
#include "lucent/log.h"
#include "pipewire_session.hpp"
#include "stream_wire.hpp"

namespace opensu::stream {

namespace {

/// Lock-free handoff of captured chunks, with their capture times, from one writer to one reader.
class SoundHandoff {
  public:
    /// On the real-time thread; false when the reader is so far behind the chunk does not fit.
    bool put(std::span<const float> samples, std::uint64_t capturedUs) {
        std::uint32_t at = 0;
        std::uint32_t chunkAt = 0;
        const std::int32_t filled = spa_ringbuffer_get_write_index(&sampleIndex_, &at);
        const std::int32_t chunksFilled = spa_ringbuffer_get_write_index(&chunkIndex_, &chunkAt);
        if (static_cast<std::size_t>(filled) + samples.size() > sampleCapacity ||
            static_cast<std::size_t>(chunksFilled) >= chunkCapacity) {
            return false;
        }
        const auto count = static_cast<std::uint32_t>(samples.size());
        spa_ringbuffer_write_data(&sampleIndex_, samples_.data(), sampleCapacity * sizeof(float),
                                  (at & (sampleCapacity - 1)) * sizeof(float), samples.data(),
                                  count * sizeof(float));
        spa_ringbuffer_write_update(&sampleIndex_, static_cast<std::int32_t>(at + count));
        chunks_.at(chunkAt & (chunkCapacity - 1)) =
            Chunk{.samples = count, .capturedUs = capturedUs};
        spa_ringbuffer_write_update(&chunkIndex_, static_cast<std::int32_t>(chunkAt + 1));
        return true;
    }

    /// On the reader's thread: hands each chunk put since the last call to `take`, in order.
    void drain(const std::function<void(std::span<const float>, std::uint64_t)>& take) {
        std::uint32_t chunkAt = 0;
        for (std::int32_t left = spa_ringbuffer_get_read_index(&chunkIndex_, &chunkAt); left > 0;
             --left, ++chunkAt) {
            const Chunk chunk = chunks_.at(chunkAt & (chunkCapacity - 1));
            std::uint32_t at = 0;
            spa_ringbuffer_get_read_index(&sampleIndex_, &at);
            taken_.resize(chunk.samples);
            spa_ringbuffer_read_data(&sampleIndex_, samples_.data(), sampleCapacity * sizeof(float),
                                     (at & (sampleCapacity - 1)) * sizeof(float), taken_.data(),
                                     chunk.samples * sizeof(float));
            spa_ringbuffer_read_update(&sampleIndex_,
                                       static_cast<std::int32_t>(at + chunk.samples));
            spa_ringbuffer_read_update(&chunkIndex_, static_cast<std::int32_t>(chunkAt + 1));
            take(taken_, chunk.capturedUs);
        }
    }

  private:
    /// About 1.4 s of 48 kHz stereo: the reader may stall that long before sound is lost.
    static constexpr std::uint32_t sampleCapacity = 1U << 17U;
    static constexpr std::uint32_t chunkCapacity = 1U << 10U;
    struct Chunk {
        std::uint32_t samples{0};
        std::uint64_t capturedUs{0};
    };
    std::vector<float> samples_ = std::vector<float>(sampleCapacity);
    std::array<Chunk, chunkCapacity> chunks_{};
    spa_ringbuffer sampleIndex_{};
    spa_ringbuffer chunkIndex_{};
    std::vector<float> taken_;
};

} // namespace

class GameSound::Sink {
  public:
    Sink(const std::string& name,
         std::function<void(std::span<const float>, std::uint64_t)> samples)
        : samples_{std::move(samples)}, session_{"opensu-sound"} {
        const PipeWireSession::Lock lock{session_};
        try {
            open(name, lock);
        } catch (...) {
            drop();
            throw;
        }
    }
    ~Sink() {
        const PipeWireSession::Lock lock{session_};
        drop();
        if (frames_ > 0 && lastUs_ > firstUs_) {
            const double seconds = static_cast<double>(lastUs_ - firstUs_) / 1e6;
            lucent::info("sound",
                         "took {} frames of the game's sound in {:.1f} s ({:.0f} a second), {} "
                         "waits over 50 ms, {} chunks lost waiting to be sent",
                         frames_, seconds, static_cast<double>(frames_) / seconds, longWaits_,
                         overruns_);
        }
    }
    Sink(const Sink&) = delete;
    Sink& operator=(const Sink&) = delete;
    Sink(Sink&&) = delete;
    Sink& operator=(Sink&&) = delete;

    void adopt(const std::function<bool(std::int32_t)>& owns) {
        std::vector<std::int32_t> asked;
        {
            const PipeWireSession::Lock lock{session_};
            for (const auto& [node, stream] : outputs_) {
                if (!stream.moved && stream.process > 0) {
                    asked.push_back(stream.process);
                }
            }
        }
        std::erase_if(asked, [&owns](std::int32_t process) {
            return !owns(process);
        });
        if (asked.empty()) {
            return;
        }
        const PipeWireSession::Lock lock{session_};
        processes_.insert(asked.begin(), asked.end());
        moveStreams();
    }

  private:
    void open(const std::string& name, const PipeWireSession::Lock& lock) {
        if (!name.empty()) {
            sinkName_ = name;
            registry_ = pw_core_get_registry(session_.core(), PW_VERSION_REGISTRY, 0);
            pw_registry_add_listener(registry_, &registryListener_, &registryEvents, this);
            pw_properties* sinkProps = pw_properties_new(
                "factory.name", "support.null-audio-sink", PW_KEY_NODE_NAME, name.c_str(),
                PW_KEY_NODE_DESCRIPTION, OPENSU_DISPLAY_NAME " remote play", PW_KEY_MEDIA_CLASS,
                "Audio/Sink", "audio.position", "FL,FR", "audio.rate", "48000", "object.linger",
                "false", nullptr);
            sink_ = static_cast<pw_proxy*>(
                pw_core_create_object(session_.core(), "adapter", PW_TYPE_INTERFACE_Node,
                                      PW_VERSION_NODE, &sinkProps->dict, 0));
            pw_properties_free(sinkProps);
            if (sink_ == nullptr) {
                throw std::runtime_error{"cannot make the game's sound a sink of its own"};
            }
            session_.settle(lock);
        }

        // Without a target the session manager links the capture to the default output's monitor.
        pw_properties* props = pw_properties_new(
            PW_KEY_MEDIA_TYPE, "Audio", PW_KEY_MEDIA_CATEGORY, "Capture", PW_KEY_MEDIA_ROLE, "Game",
            PW_KEY_STREAM_CAPTURE_SINK, "true", PW_KEY_NODE_LATENCY, "480/48000", nullptr);
        if (!name.empty()) {
            pw_properties_set(props, PW_KEY_TARGET_OBJECT, name.c_str());
        }
        stream_ = pw_stream_new(session_.core(), OPENSU_DISPLAY_NAME " remote play sound", props);
        if (stream_ == nullptr) {
            throw std::runtime_error{"cannot listen to the game's sound"};
        }
        static constexpr pw_stream_events events{
            .version = PW_VERSION_STREAM_EVENTS,
            .destroy = nullptr,
            .state_changed = &Sink::onStateChanged,
            .control_info = nullptr,
            .io_changed = nullptr,
            .param_changed = nullptr,
            .add_buffer = nullptr,
            .remove_buffer = nullptr,
            .process = &Sink::onProcess,
            .drained = nullptr,
            .command = nullptr,
            .trigger_done = nullptr,
        };
        pw_stream_add_listener(stream_, &listener_, &events, this);
        std::array<std::uint8_t, 1024> buffer{};
        spa_pod_builder builder{};
        spa_pod_builder_init(&builder, buffer.data(), buffer.size());
        spa_audio_info_raw info{};
        info.format = SPA_AUDIO_FORMAT_F32;
        info.rate = 48000;
        info.channels = 2;
        info.position[0] = SPA_AUDIO_CHANNEL_FL;
        info.position[1] = SPA_AUDIO_CHANNEL_FR;
        std::array<const spa_pod*, 1> params{
            spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat, &info)};
        drain_ = pw_loop_add_event(pw_thread_loop_get_loop(session_.loop()), &Sink::onDrain, this);
        if (drain_ == nullptr) {
            throw std::runtime_error{"cannot hand the game's sound to its sender"};
        }
        PipeWireSession::connectInput(stream_, params, "cannot listen to the game's sound",
                                      PipeWireSession::Processing::RealTime);
        if (name.empty()) {
            lucent::info("sound", "the game's sound is what this computer's output plays");
        } else {
            lucent::info("sound", "the game plays into PipeWire sink {}", name);
        }
    }

    void drop() noexcept {
        for (auto& [id, output] : outputs_) {
            pw_proxy_destroy(output.node);
        }
        outputs_.clear();
        if (metadata_ != nullptr) {
            pw_proxy_destroy(reinterpret_cast<pw_proxy*>(metadata_));
            metadata_ = nullptr;
        }
        if (registry_ != nullptr) {
            pw_proxy_destroy(reinterpret_cast<pw_proxy*>(registry_));
            registry_ = nullptr;
        }
        if (stream_ != nullptr) {
            pw_stream_destroy(stream_);
            stream_ = nullptr;
        }
        if (drain_ != nullptr) {
            pw_loop_destroy_source(pw_thread_loop_get_loop(session_.loop()), drain_);
            drain_ = nullptr;
        }
        if (sink_ != nullptr) {
            pw_proxy_destroy(sink_);
            sink_ = nullptr;
        }
    }

    /// Points each stream of the adopted processes at the sink, once.
    void moveStreams() {
        if (metadata_ == nullptr || sinkSerial_.empty()) {
            return;
        }
        for (auto& [node, stream] : outputs_) {
            if (!stream.moved && processes_.contains(stream.process)) {
                stream.moved = true;
                lucent::info("sound", "the game's stream {} goes to the remote sink", node);
                pw_metadata_set_property(metadata_, node, "target.object", "Spa:Id",
                                         sinkSerial_.c_str());
            }
        }
    }

    static void onGlobal(void* data, std::uint32_t id, std::uint32_t /*permissions*/,
                         const char* type, std::uint32_t /*version*/, const spa_dict* props) {
        auto* self = static_cast<Sink*>(data);
        const auto value = [props](const char* key) {
            const char* found = props != nullptr ? spa_dict_lookup(props, key) : nullptr;
            return std::string_view{found != nullptr ? found : ""};
        };
        if (std::string_view{type} == PW_TYPE_INTERFACE_Metadata &&
            value(PW_KEY_METADATA_NAME) == "default" && self->metadata_ == nullptr) {
            self->metadata_ = static_cast<pw_metadata*>(
                pw_registry_bind(self->registry_, id, type, PW_VERSION_METADATA, 0));
        } else if (std::string_view{type} == PW_TYPE_INTERFACE_Node) {
            if (value(PW_KEY_NODE_NAME) == self->sinkName_) {
                self->sinkSerial_ = value(PW_KEY_OBJECT_SERIAL);
            } else if (value(PW_KEY_MEDIA_CLASS) == "Stream/Output/Audio") {
                self->watchOutput(id, type);
            }
        }
        self->moveStreams();
    }

    /// The process of a stream is only in the node's own info, never in the registry's.
    void watchOutput(std::uint32_t id, const char* type) {
        const auto [found, added] = outputs_.try_emplace(id);
        if (!added) {
            return;
        }
        Output& output = found->second;
        output.sink = this;
        output.node =
            static_cast<pw_proxy*>(pw_registry_bind(registry_, id, type, PW_VERSION_NODE, 0));
        pw_node_add_listener(reinterpret_cast<pw_node*>(output.node), &output.listener, &nodeEvents,
                             &output);
    }

    static void onNodeInfo(void* data, const pw_node_info* info) {
        auto& output = *static_cast<Output*>(data);
        const char* text =
            info->props != nullptr ? spa_dict_lookup(info->props, PW_KEY_APP_PROCESS_ID) : nullptr;
        if (text == nullptr) {
            return;
        }
        const std::string_view digits{text};
        std::from_chars(digits.data(), digits.data() + digits.size(), output.process);
        output.sink->moveStreams();
    }

    static void onGlobalRemove(void* data, std::uint32_t id) {
        auto& outputs = static_cast<Sink*>(data)->outputs_;
        if (const auto found = outputs.find(id); found != outputs.end()) {
            pw_proxy_destroy(found->second.node);
            outputs.erase(found);
        }
    }

    static void onStateChanged(void* /*data*/, pw_stream_state /*old*/, pw_stream_state state,
                               const char* error) {
        lucent::info("sound", "the game's sound is {}{}{}", pw_stream_state_as_string(state),
                     error != nullptr ? ": " : "", error != nullptr ? error : "");
    }

    /// On PipeWire's real-time thread, which load does not starve: a missed cycle is sound lost.
    static void onProcess(void* data) {
        auto& self = *static_cast<Sink*>(data);
        pw_buffer* buffer = pw_stream_dequeue_buffer(self.stream_);
        if (buffer == nullptr) {
            return;
        }
        const spa_data& plane = buffer->buffer->datas[0];
        if (plane.data != nullptr && plane.chunk != nullptr && self.samples_) {
            const std::uint32_t offset = std::min(plane.chunk->offset, plane.maxsize);
            const std::uint32_t size = std::min(plane.chunk->size, plane.maxsize - offset);
            const std::uint64_t now = wire::nowMicros();
            if (self.frames_ == 0) {
                self.firstUs_ = now;
            } else if (now - self.lastUs_ > longWaitUs) {
                ++self.longWaits_;
            }
            self.lastUs_ = now;
            self.frames_ += size / (sizeof(float) * 2);
            if (!self.handoff_.put({reinterpret_cast<const float*>(
                                        static_cast<const std::uint8_t*>(plane.data) + offset),
                                    size / sizeof(float)},
                                   now)) {
                ++self.overruns_;
            }
        }
        pw_stream_queue_buffer(self.stream_, buffer);
        pw_loop_signal_event(pw_thread_loop_get_loop(self.session_.loop()), self.drain_);
    }

    static void onDrain(void* data, std::uint64_t /*count*/) {
        auto& self = *static_cast<Sink*>(data);
        self.handoff_.drain(self.samples_);
    }

    /// How much sound came and how evenly, for the log line at the end.
    static constexpr std::uint64_t longWaitUs = 50'000;
    std::uint64_t frames_{0};
    std::uint64_t firstUs_{0};
    std::uint64_t lastUs_{0};
    std::uint64_t longWaits_{0};
    std::uint64_t overruns_{0};
    SoundHandoff handoff_;
    std::function<void(std::span<const float>, std::uint64_t)> samples_;
    PipeWireSession session_;
    struct Output {
        Sink* sink{nullptr};
        pw_proxy* node{nullptr};
        spa_hook listener{};
        std::int32_t process{0};
        bool moved{false};
    };

    static constexpr pw_node_events nodeEvents{
        .version = PW_VERSION_NODE_EVENTS,
        .info = &Sink::onNodeInfo,
        .param = nullptr,
    };

    static constexpr pw_registry_events registryEvents{
        .version = PW_VERSION_REGISTRY_EVENTS,
        .global = &Sink::onGlobal,
        .global_remove = &Sink::onGlobalRemove,
    };

    std::string sinkName_;
    std::string sinkSerial_;
    std::map<std::uint32_t, Output> outputs_;
    std::set<std::int32_t> processes_;
    pw_registry* registry_{};
    pw_metadata* metadata_{};
    spa_hook registryListener_{};
    pw_proxy* sink_{};
    pw_stream* stream_{};
    spa_hook listener_{};
    spa_source* drain_{};
};

GameSound::GameSound(Setup setup)
    : sinkName_{std::move(setup.sinkName)},
      sink_{std::make_unique<Sink>(sinkName_, std::move(setup.samples))} {
}

GameSound::~GameSound() = default;

void GameSound::adopt(const std::function<bool(std::int32_t)>& owns) {
    sink_->adopt(owns);
}

std::vector<std::string> GameSound::environment() const {
    if (sinkName_.empty()) {
        return {};
    }
    return {"PIPEWIRE_NODE=" + sinkName_, "PULSE_SINK=" + sinkName_};
}

} // namespace opensu::stream
