// openSU's stream on a PipeWire and WirePlumber of the test's own, whose saved state has it muted,
// as a desktop's mixer leaves it: the interface sounds still play. Skipped without the programs.
#include "sdl_sound_player.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <nlohmann/json.hpp>

#include "launch/command.hpp"
#include "own_pipewire.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::audio::SdlSoundPlayer;
using opensu::test::awaited;
using opensu::test::defaultSink;
using opensu::test::expect;
using opensu::test::missing;
using opensu::test::ownServers;
using opensu::test::Service;
using opensu::test::skipped;
using opensu::test::write;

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
    if (const auto program = missing({"pipewire", "wireplumber", "pw-dump"})) {
        std::printf("saved_mute: skipped, no %s\n", program->c_str());
        return skipped;
    }
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "saved-mute"};
    // A socket's path has to be short, which the build tree's need not be.
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");
    const opensu::test::ScratchDir sockets{
        runtime != nullptr ? fs::path{runtime} : fs::temp_directory_path(), "opensu-saved-mute"};
    write(scratch.path() / "state/wireplumber/stream-properties",
          "[stream-properties]\nOutput/Audio:application.name:saved-mute={\"mute\":true, "
          "\"volume\":1.0, \"channelMap\":[\"FL\", \"FR\"], \"channelVolumes\":[1.0, 1.0]}\n");
    ownServers(sockets.path(), scratch.path(), "saved-mute-sink", "Test");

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
