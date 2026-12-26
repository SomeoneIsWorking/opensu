// openSU's stream on a PipeWire and WirePlumber of the test's own, whose saved state has it muted,
// as a desktop's mixer leaves it: the interface sounds still play. Skipped without the programs.
#include "sdl_sound_player.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <nlohmann/json.hpp>

#include "launch/command.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::audio::SdlSoundPlayer;
using opensu::test::expect;
using std::chrono::seconds;

constexpr int skipped = 77;

void write(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file} << text;
}

/// A program that runs until this ends.
class Service {
  public:
    explicit Service(std::string program)
        : thread_{[program = std::move(program)](const std::stop_token& stop) {
              static_cast<void>(opensu::launch::runStreaming(
                  program, {},
                  [](std::string_view) {
                  },
                  stop));
          }} {
    }

  private:
    std::jthread thread_;
};

/// `ask` until it answers.
template <typename Ask> auto awaited(Ask ask) {
    const auto limit = std::chrono::steady_clock::now() + seconds{10};
    auto answer = ask();
    while (!answer && std::chrono::steady_clock::now() < limit) {
        std::this_thread::sleep_for(std::chrono::milliseconds{50});
        answer = ask();
    }
    return answer;
}

/// Whether the node whose `property` is `name` is muted; none while it does not run.
std::optional<bool> muted(const char* property, std::string_view name) {
    const auto dump = opensu::launch::runCaptured("pw-dump", {});
    if (!dump || dump->status != 0) {
        return std::nullopt;
    }
    for (const nlohmann::json& object : nlohmann::json::parse(dump->output)) {
        const nlohmann::json info = object.value("info", nlohmann::json{});
        if (!info.is_object() || !info.contains("props") || !info.contains("params") ||
            info["props"].value(property, "") != name) {
            continue;
        }
        for (const nlohmann::json& props : info["params"].value("Props", nlohmann::json::array())) {
            if (props.contains("mute")) {
                return props["mute"].get<bool>();
            }
        }
    }
    return std::nullopt;
}

/// The sink WirePlumber made the default, which it does once its scripts run.
std::optional<std::string> defaultSink() {
    const auto dump = opensu::launch::runCaptured("pw-dump", {});
    if (!dump || dump->status != 0) {
        return std::nullopt;
    }
    for (const nlohmann::json& object : nlohmann::json::parse(dump->output)) {
        for (const nlohmann::json& entry : object.value("metadata", nlohmann::json::array())) {
            if (entry.value("key", "") == "default.audio.sink" && entry["value"].is_object()) {
                return entry["value"].value("name", "");
            }
        }
    }
    return std::nullopt;
}

/// The player opens its device only once its stream is linked, which is after the saved state is
/// put on it.
std::optional<bool> playerMuted() {
    SdlSoundPlayer player;
    player.open();
    if (!player.ready()) {
        return std::nullopt;
    }
    return awaited([] {
        return muted("application.name", "saved-mute");
    });
}

struct Heard {
    bool sink{false};
    bool wireplumber{false};
    std::optional<bool> restoredMuted;
    std::optional<bool> ownMuted;
};

/// What becomes of the player's stream on servers of the test's own, which end with this.
Heard listen() {
    Heard heard;
    const Service pipewire{"pipewire"};
    heard.sink = awaited([] {
                     return muted("node.name", "saved-mute-sink");
                 }).has_value();
    if (!heard.sink) {
        return heard;
    }
    const Service wireplumber{"wireplumber"};
    heard.wireplumber = awaited(defaultSink).has_value();
    if (!heard.wireplumber) {
        return heard;
    }
    SDL_SetAppMetadata("saved-mute", nullptr, nullptr);
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "pipewire", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_PIPEWIRE_RESTORE_STREAM, "1", SDL_HINT_OVERRIDE);
    heard.restoredMuted = playerMuted();
    SDL_ResetHint(SDL_HINT_AUDIO_PIPEWIRE_RESTORE_STREAM);
    heard.ownMuted = playerMuted();
    return heard;
}

} // namespace

int main() try {
    for (const char* program : {"pipewire", "wireplumber", "pw-dump"}) {
        const auto version = opensu::launch::runCaptured(program, {"--version"});
        if (!version || version->status != 0) {
            std::printf("saved_mute: skipped, no %s\n", program);
            return skipped;
        }
    }
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "saved-mute"};
    // A socket's path has to be short, which the build tree's need not be.
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");
    const opensu::test::ScratchDir sockets{
        runtime != nullptr ? fs::path{runtime} : fs::temp_directory_path(), "opensu-saved-mute"};
    write(scratch.path() / "config/pipewire/pipewire.conf.d/sink.conf",
          "context.objects = [ { factory = adapter args = { factory.name = support.null-audio-sink "
          "node.name = saved-mute-sink node.description = Test media.class = Audio/Sink "
          "audio.position = [ FL FR ] "
          "object.linger = true } } ]\n");
    write(scratch.path() / "config/wireplumber/wireplumber.conf.d/test.conf",
          "wireplumber.profiles = { main = { hardware.audio = disabled hardware.bluetooth = "
          "disabled hardware.video-capture = disabled support.dbus = disabled } }\n");
    write(scratch.path() / "state/wireplumber/stream-properties",
          "[stream-properties]\nOutput/Audio:application.name:saved-mute={\"mute\":true, "
          "\"volume\":1.0, \"channelMap\":[\"FL\", \"FR\"], \"channelVolumes\":[1.0, 1.0]}\n");
    ::setenv("XDG_RUNTIME_DIR", sockets.path().c_str(), 1);
    ::setenv("XDG_CONFIG_HOME", (scratch.path() / "config").c_str(), 1);
    ::setenv("XDG_STATE_HOME", (scratch.path() / "state").c_str(), 1);
    ::setenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nonexistent", 1);
    ::unsetenv("PIPEWIRE_REMOTE");
    ::unsetenv("PIPEWIRE_NODE");

    const Heard heard = listen();
    expect(heard.sink, "PipeWire has the test's sink");
    expect(heard.wireplumber, "WirePlumber runs");
    expect(heard.restoredMuted == std::optional{true},
           "a stream that takes the saved state is muted");
    expect(heard.ownMuted == std::optional{false}, "openSU's is not");
    std::printf("saved_mute: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
