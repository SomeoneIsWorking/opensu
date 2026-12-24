#include <algorithm>
#include <array>
#include <charconv>
#include <exception>
#include <map>
#include <set>
#include <string_view>
#include <utility>

#include <spa/param/props.h>
#include <spa/pod/builder.h>

#include "game_streams.hpp"
#include "lucent/log.h"
#include "pipewire_session.hpp"

namespace opensu::stream {

class GameStreams::Streams {
  public:
    Streams() : session_{"opensu-levels"} {
        const PipeWireSession::Lock lock{session_};
        registry_ = pw_core_get_registry(session_.core(), PW_VERSION_REGISTRY, 0);
        pw_registry_add_listener(registry_, &registryListener_, &registryEvents, this);
    }
    ~Streams() {
        const PipeWireSession::Lock lock{session_};
        voices_.clear();
        apply();
        try {
            session_.settle(lock);
        } catch (const std::exception& failure) {
            lucent::info("sound", "a game may keep its lowered level: {}", failure.what());
        }
        for (auto& [id, stream] : streams_) {
            pw_proxy_destroy(stream.node);
        }
        pw_proxy_destroy(reinterpret_cast<pw_proxy*>(registry_));
    }
    Streams(const Streams&) = delete;
    Streams& operator=(const Streams&) = delete;
    Streams(Streams&&) = delete;
    Streams& operator=(Streams&&) = delete;

    std::vector<std::int32_t> playing() const {
        const PipeWireSession::Lock lock{session_};
        std::set<std::int32_t> processes;
        for (const auto& [id, stream] : streams_) {
            if (stream.process > 0) {
                processes.insert(stream.process);
            }
        }
        return {processes.begin(), processes.end()};
    }

    void play(std::vector<GameVoice> voices) {
        const PipeWireSession::Lock lock{session_};
        voices_ = std::move(voices);
        apply();
    }

  private:
    struct Stream {
        Streams* owner{nullptr};
        pw_proxy* node{nullptr};
        spa_hook listener{};
        std::int32_t process{0};
        float level{1.0f};
    };

    void apply() {
        for (auto& [id, stream] : streams_) {
            const auto voice = std::ranges::find_if(voices_, [&stream](const GameVoice& each) {
                return std::ranges::find(each.processes, stream.process) != each.processes.end();
            });
            const float level = voice == voices_.end() ? 1.0f : voice->level;
            if (level != stream.level) {
                stream.level = level;
                set(stream);
                lucent::info("sound", "the stream {} of process {} plays at {:.2f}", id,
                             stream.process, level);
            }
        }
    }

    /// The soft level, which the session manager does not keep for the program's next start, as it
    /// does the stream's own volume.
    static void set(const Stream& stream) {
        std::array<std::uint8_t, 256> buffer{};
        spa_pod_builder builder{};
        spa_pod_builder_init(&builder, buffer.data(), buffer.size());
        spa_pod_frame frame{};
        spa_pod_builder_push_object(&builder, &frame, SPA_TYPE_OBJECT_Props, SPA_PARAM_Props);
        spa_pod_builder_prop(&builder, SPA_PROP_softMute, 0);
        spa_pod_builder_bool(&builder, stream.level <= 0.0f);
        const std::array<float, 2> levels{stream.level, stream.level};
        spa_pod_builder_prop(&builder, SPA_PROP_softVolumes, 0);
        spa_pod_builder_array(&builder, sizeof(float), SPA_TYPE_Float, levels.size(),
                              levels.data());
        const auto* props = static_cast<const spa_pod*>(spa_pod_builder_pop(&builder, &frame));
        pw_node_set_param(reinterpret_cast<pw_node*>(stream.node), SPA_PARAM_Props, 0, props);
    }

    static void onGlobal(void* data, std::uint32_t id, std::uint32_t /*permissions*/,
                         const char* type, std::uint32_t /*version*/, const spa_dict* props) {
        auto* self = static_cast<Streams*>(data);
        const char* media = props != nullptr ? spa_dict_lookup(props, PW_KEY_MEDIA_CLASS) : nullptr;
        if (std::string_view{type} != PW_TYPE_INTERFACE_Node || media == nullptr ||
            std::string_view{media} != "Stream/Output/Audio") {
            return;
        }
        const auto [found, added] = self->streams_.try_emplace(id);
        if (!added) {
            return;
        }
        Stream& stream = found->second;
        stream.owner = self;
        stream.node =
            static_cast<pw_proxy*>(pw_registry_bind(self->registry_, id, type, PW_VERSION_NODE, 0));
        pw_node_add_listener(reinterpret_cast<pw_node*>(stream.node), &stream.listener, &nodeEvents,
                             &stream);
    }

    static void onGlobalRemove(void* data, std::uint32_t id) {
        auto& streams = static_cast<Streams*>(data)->streams_;
        if (const auto found = streams.find(id); found != streams.end()) {
            pw_proxy_destroy(found->second.node);
            streams.erase(found);
        }
    }

    /// The process of a stream is only in the node's own info, never in the registry's.
    static void onNodeInfo(void* data, const pw_node_info* info) {
        auto& stream = *static_cast<Stream*>(data);
        const char* text =
            info->props != nullptr ? spa_dict_lookup(info->props, PW_KEY_APP_PROCESS_ID) : nullptr;
        if (text == nullptr) {
            return;
        }
        const std::string_view digits{text};
        std::from_chars(digits.data(), digits.data() + digits.size(), stream.process);
        stream.owner->apply();
    }

    static constexpr pw_node_events nodeEvents{
        .version = PW_VERSION_NODE_EVENTS,
        .info = &Streams::onNodeInfo,
        .param = nullptr,
    };
    static constexpr pw_registry_events registryEvents{
        .version = PW_VERSION_REGISTRY_EVENTS,
        .global = &Streams::onGlobal,
        .global_remove = &Streams::onGlobalRemove,
    };

    mutable PipeWireSession session_;
    pw_registry* registry_{};
    spa_hook registryListener_{};
    std::map<std::uint32_t, Stream> streams_;
    std::vector<GameVoice> voices_;
};

GameStreams::GameStreams() : streams_{std::make_unique<Streams>()} {
}

GameStreams::~GameStreams() = default;

std::vector<std::int32_t> GameStreams::playing() const {
    return streams_->playing();
}

void GameStreams::play(std::vector<GameVoice> voices) {
    streams_->play(std::move(voices));
}

bool GameStreams::supported() noexcept {
    return true;
}

} // namespace opensu::stream
