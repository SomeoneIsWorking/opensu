// hidden_game_sound — a hidden run's games are heard by nobody: they play into a sink of the run's
// own (`stream::GameSound`), which goes with this process, or into nothing where none can be made.
#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "launch/process_id.hpp"
#include "stream/game_sound.hpp"

namespace opensu::app {

class HiddenGameSound {
  public:
    using Clock = std::chrono::steady_clock;

    /// Whether this run's games are to be silent: it is hidden, without `--sound`, and its own
    /// environment names no sink.
    explicit HiddenGameSound(bool silences) : silences_{silences} {
    }

    [[nodiscard]] bool silences() const noexcept {
        return silences_;
    }
    /// What a game's environment needs to be silent: the sink, made for the first game, or
    /// without one (no PipeWire) sound libraries that open no device.
    [[nodiscard]] std::vector<std::string> environment();
    /// Moves what the games' processes play elsewhere into the sink, asked for about once a
    /// second.
    void follow(Clock::time_point now,
                const std::function<std::vector<launch::ProcessId>()>& processes);

  private:
    bool silences_;
    std::unique_ptr<stream::GameSound> sink_;
    Clock::time_point followed_{};
};

} // namespace opensu::app
