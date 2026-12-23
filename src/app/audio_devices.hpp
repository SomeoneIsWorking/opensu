// audio_devices — the sound outputs and inputs the player can choose between and each one's own
// volume, through the volume owner. The lists are read when asked for, not on a timer, because
// reading them runs the mixer's own program.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "audio/system_volume.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

class AudioDevices {
  public:
    explicit AudioDevices(audio::SystemVolume& volume) noexcept : volume_{volume} {
    }

    /// Reads the outputs and the inputs again.
    void refresh();
    [[nodiscard]] const std::vector<audio::AudioDevice>& sinks() const noexcept {
        return sinks_.get();
    }
    /// The outputs as last read, to watch.
    [[nodiscard]] const observe::Observable<std::vector<audio::AudioDevice>>&
    observed() const noexcept {
        return sinks_;
    }
    [[nodiscard]] const std::vector<audio::AudioDevice>& sources() const noexcept {
        return sources_.get();
    }
    [[nodiscard]] const observe::Observable<std::vector<audio::AudioDevice>>&
    observedSources() const noexcept {
        return sources_;
    }
    /// The default output, or nothing when none is known.
    [[nodiscard]] const audio::AudioDevice* current() const;
    /// Makes output `id` the default; empty when done, else why not. Reads the list again.
    std::string choose(const std::string& id);
    /// Makes input `id` the default, the same way.
    std::string chooseSource(const std::string& id);
    /// Sets output or input `id`'s own volume; empty when done, else why not. Reads them again.
    std::string setSinkPercent(const std::string& id, int percent);
    std::string setSourcePercent(const std::string& id, int percent);
    /// Why the outputs cannot be listed, or empty when they can.
    [[nodiscard]] std::string unavailable() const;

  private:
    audio::SystemVolume& volume_;
    observe::Observable<std::vector<audio::AudioDevice>> sinks_;
    observe::Observable<std::vector<audio::AudioDevice>> sources_;
};

} // namespace opensu::app
