// A PipeWire and WirePlumber of a test's own, away from the machine's: their programs, files and
// environment.
#pragma once

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include <nlohmann/json.hpp>

#include "launch/command.hpp"

namespace opensu::test {

namespace fs = std::filesystem;

/// A test's exit code when a program it needs is not there.
inline constexpr int skipped = 77;

inline void write(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file} << text;
}

/// A program that runs until this ends.
class Service {
  public:
    explicit Service(std::string program)
        : thread_{[program = std::move(program)](const std::stop_token& stop) {
              static_cast<void>(launch::runStreaming(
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
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds{10};
    auto answer = ask();
    while (!answer && std::chrono::steady_clock::now() < limit) {
        std::this_thread::sleep_for(std::chrono::milliseconds{50});
        answer = ask();
    }
    return answer;
}

/// The sink WirePlumber made the default, which it does once its scripts run.
inline std::optional<std::string> defaultSink() {
    const auto dump = launch::runCaptured("pw-dump", {});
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

/// The first of `programs` that is not installed.
inline std::optional<std::string> missing(std::initializer_list<const char*> programs) {
    for (const char* program : programs) {
        const auto version = launch::runCaptured(program, {"--version"});
        if (!version || version->status != 0) {
            return program;
        }
    }
    return std::nullopt;
}

/// The servers started from here on keep their sockets in `sockets`, and their settings and state
/// in `files`: no device of the machine's, one sink `name` described as `description`.
inline void ownServers(const fs::path& sockets, const fs::path& files, const std::string& name,
                       const std::string& description) {
    write(files / "config/pipewire/pipewire.conf.d/sink.conf",
          "context.objects = [ { factory = adapter args = { factory.name = support.null-audio-sink "
          "node.name = " +
              name + " node.description = " + description +
              " media.class = Audio/Sink audio.position = [ FL FR ] object.linger = true } } ]\n");
    write(files / "config/wireplumber/wireplumber.conf.d/test.conf",
          "wireplumber.profiles = { main = { hardware.audio = disabled hardware.bluetooth = "
          "disabled hardware.video-capture = disabled support.dbus = disabled } }\n");
    ::setenv("XDG_RUNTIME_DIR", sockets.c_str(), 1);
    ::setenv("XDG_CONFIG_HOME", (files / "config").c_str(), 1);
    ::setenv("XDG_STATE_HOME", (files / "state").c_str(), 1);
    ::setenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nonexistent", 1);
    ::unsetenv("PIPEWIRE_REMOTE");
    ::unsetenv("PIPEWIRE_NODE");
}

} // namespace opensu::test
