// audio_outputs — the sound outputs the player can choose between, through the volume owner. The
// list is read when asked for, not on a timer, because reading it runs the mixer's own program.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "audio/system_volume.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

class AudioOutputs {
  public:
    explicit AudioOutputs(audio::SystemVolume& volume) noexcept : volume_{volume} {
    }

    /// Reads the outputs again.
    void refresh();
    [[nodiscard]] const std::vector<audio::AudioSink>& sinks() const noexcept {
        return sinks_.get();
    }
    /// The outputs as last read, to watch.
    [[nodiscard]] const observe::Observable<std::vector<audio::AudioSink>>&
    observed() const noexcept {
        return sinks_;
    }
    /// The default output, or nothing when none is known.
    [[nodiscard]] const audio::AudioSink* current() const;
    /// Makes output `id` the default; empty when done, else why not. Reads the list again.
    std::string choose(const std::string& id);
    /// Why the outputs cannot be listed, or empty when they can.
    [[nodiscard]] std::string unavailable() const;

  private:
    audio::SystemVolume& volume_;
    observe::Observable<std::vector<audio::AudioSink>> sinks_;
};

} // namespace opensu::app
