// A live sound keeps playing when its output goes away and comes back under the same name, as a
// television's does when the picture leaves it: on PipeWire and WirePlumber servers of the test's
// own. Skipped without the programs.
#include "sdl_sound_player.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <SDL3/SDL_hints.h>
#include <nlohmann/json.hpp>

#include "launch/command.hpp"
#include "own_pipewire.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::audio::LiveSound;
using opensu::audio::SdlSoundPlayer;
using opensu::test::awaited;
using opensu::test::defaultSink;
using opensu::test::expect;
using opensu::test::missing;
using opensu::test::ownServers;
using opensu::test::Service;
using opensu::test::skipped;
using std::chrono::milliseconds;
using std::chrono::seconds;
using Clock = SdlSoundPlayer::Clock;

constexpr const char* sinkName = "return-sink";
constexpr const char* sinkDescription = "Television";

/// The test's sink, by the number it has now.
std::optional<std::string> sinkId() {
    const auto dump = opensu::launch::runCaptured("pw-dump", {});
    if (!dump || dump->status != 0) {
        return std::nullopt;
    }
    for (const nlohmann::json& object : nlohmann::json::parse(dump->output)) {
        const nlohmann::json info = object.value("info", nlohmann::json{});
        if (info.is_object() && info.contains("props") &&
            info["props"].value("node.name", "") == sinkName) {
            return std::to_string(object["id"].get<int>());
        }
    }
    return std::nullopt;
}

/// Whether the test's PipeWire did what `arguments` ask.
bool pwCli(const std::vector<std::string>& arguments) {
    const auto asked = opensu::launch::runCaptured("pw-cli", arguments);
    return asked && asked->status == 0;
}

/// Feeds `live` a steady level, as a game's stream does, and has the player follow its output, for
/// `time`.
void stream(SdlSoundPlayer& player, LiveSound& live, milliseconds time) {
    const std::vector<float> packet(960, 0.5F);
    const auto end = Clock::now() + time;
    auto next = Clock::now();
    while (Clock::now() < end) {
        live.feed(packet);
        player.follow(sinkDescription, Clock::now());
        next += milliseconds{10};
        std::this_thread::sleep_until(next);
    }
}

/// Whether the sink gets sound while `live` is fed.
bool heard(SdlSoundPlayer& player, LiveSound& live, const fs::path& file) {
    auto recording = std::async(std::launch::async, [&file] {
        return opensu::launch::runCaptured("timeout", {"2", "pw-record", "--target", sinkName, "-P",
                                                       "{ stream.capture.sink = true }", "--format",
                                                       "s16", file.string()});
    });
    stream(player, live, milliseconds{2200});
    recording.wait();
    std::ifstream in{file, std::ios::binary};
    const std::vector<char> bytes{std::istreambuf_iterator<char>{in}, {}};
    constexpr std::size_t header = 256;
    std::size_t loud = 0;
    for (std::size_t i = header; i < bytes.size(); ++i) {
        loud += bytes[i] != 0 ? 1U : 0U;
    }
    return bytes.size() > header && loud > bytes.size() / 4;
}

} // namespace

int main() try {
    if (const auto program =
            missing({"pipewire", "wireplumber", "pw-dump", "pw-cli", "pw-record"})) {
        std::printf("sink_return: skipped, no %s\n", program->c_str());
        return skipped;
    }
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "sink-return"};
    // A socket's path has to be short, which the build tree's need not be.
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");
    const opensu::test::ScratchDir sockets{
        runtime != nullptr ? fs::path{runtime} : fs::temp_directory_path(), "opensu-sink-return"};
    ownServers(sockets.path(), scratch.path(), sinkName, sinkDescription);
    const Service pipewire{"pipewire"};
    const auto first = awaited(sinkId);
    expect(first.has_value(), "PipeWire has the test's sink");
    const Service wireplumber{"wireplumber"};
    expect(awaited(defaultSink).has_value(), "WirePlumber runs");

    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "pipewire", SDL_HINT_OVERRIDE);
    SdlSoundPlayer player;
    player.follow(sinkDescription, Clock::now());
    player.open();
    expect(player.ready(), "the output opens");
    const auto live = player.live(48000, 2);
    expect(live != nullptr, "live sound plays on it");
    expect(heard(player, *live, scratch.path() / "before.wav"), "the output gets the live sound");

    expect(pwCli({"destroy", first.value_or("")}), "the output goes away");
    stream(player, *live, milliseconds{2500});
    expect(pwCli({"create-node", "adapter",
                  std::string{"{ factory.name = support.null-audio-sink node.name = "} + sinkName +
                      " node.description = " + sinkDescription +
                      " media.class = Audio/Sink audio.position = [ FL FR ] "
                      "object.linger = true }"}),
           "and is made anew");
    expect(awaited(sinkId).has_value(), "under its name");
    stream(player, *live, milliseconds{2500});
    expect(heard(player, *live, scratch.path() / "after.wav"),
           "the same live sound plays on the output that came back");
    std::printf("sink_return: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
