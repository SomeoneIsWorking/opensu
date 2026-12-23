// screenshots — a picture of what the player sees, a running game included, saved as a PNG. Only
// openSU's Gamescope has that picture, so it is asked for one with `gamescopectl`; Gamescope writes
// the file on a later frame, and the player is told once it is there.
#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "host/runner.hpp"

namespace opensu::app {

/// `openSU` in the player's Pictures folder; empty when the system names none.
[[nodiscard]] std::filesystem::path screenshotFolder();

class Screenshots {
  public:
    using Clock = std::chrono::steady_clock;
    using Say = std::function<void(const std::string& text, bool error)>;

    /// How long Gamescope has to write one.
    static constexpr std::chrono::seconds writeWait{10};

    /// Saves under `folder`, made when missing; an empty `folder` when the system has none.
    /// `insideGamescope` is whether there is a Gamescope to ask.
    Screenshots(host::Spawner spawn, bool insideGamescope, std::filesystem::path folder, Say say);

    /// Takes one, named for the local time `at`; the player hears why when it can't.
    void take(Clock::time_point now,
              std::chrono::system_clock::time_point at = std::chrono::system_clock::now());
    /// Tells the player how the one being taken went; every pass of the loop.
    void service(Clock::time_point now);

  private:
    struct Pending {
        std::filesystem::path file;
        Clock::time_point asked;
        std::unique_ptr<host::Holder> asker;
    };

    host::Spawner spawn_;
    bool insideGamescope_;
    std::filesystem::path folder_;
    Say say_;
    std::optional<Pending> pending_;
};

} // namespace opensu::app
