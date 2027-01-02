// system_volume — the one owner of the system output volume. It applies the changes openSU's
// own controls make (the Settings rows and the volume shortcuts) and watches for the ones the
// desktop or Gamescope make with the media keys, so what shows the volume watches
// `observed` and no change is applied twice. Without a mixer it refuses every change with the
// install advice.
#pragma once

#include <chrono>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "observe/observable.hpp"

#include "volume_backend.hpp"

namespace opensu::audio {

/// How much one volume step moves.
inline constexpr int volumeStep = 5;

class SystemVolume {
  public:
    /// `backend` is null when no mixer is installed.
    explicit SystemVolume(std::unique_ptr<VolumeBackend> backend);
    ~SystemVolume();
    SystemVolume(const SystemVolume&) = delete;
    SystemVolume& operator=(const SystemVolume&) = delete;

    [[nodiscard]] bool available() const noexcept {
        return backend_ != nullptr;
    }
    /// Why there is no volume control; empty when there is.
    [[nodiscard]] std::string unavailable() const;
    /// The last volume read or set; nothing before the first read or without a mixer.
    [[nodiscard]] const std::optional<VolumeState>& state() const noexcept {
        return state_.get();
    }
    /// The same to watch: told after every change, whoever made it.
    [[nodiscard]] const observe::Observable<std::optional<VolumeState>>& observed() const noexcept {
        return state_;
    }

    /// Has the volume be that of the output PipeWire names `sink`, the default one's with an empty
    /// name, and reads it when that is another than before.
    void follow(const std::string& sink);
    /// Reads the mixer now.
    void refresh();
    /// Moves the volume by `delta` percent, clamped to 0 to 100. Empty on success, else why not.
    std::string step(int delta);
    std::string setPercent(int percent);
    std::string toggleMute();
    std::string setMuted(bool muted);

    /// The mixer's outputs now; empty without a mixer or when it did not answer.
    [[nodiscard]] std::vector<AudioDevice> sinks();
    /// Makes output `id` the default and reads the volume again, which is per output. Empty on
    /// success, else why not.
    std::string setDefaultSink(const std::string& id);
    /// The mixer's inputs now, and making `id` the default one.
    [[nodiscard]] std::vector<AudioDevice> sources();
    std::string setDefaultSource(const std::string& id);
    /// Sets the own volume of an output or an input. Empty on success, else why not.
    std::string setSinkPercent(const std::string& id, int percent);
    std::string setSourcePercent(const std::string& id, int percent);

    /// Watches the mixer: reads it in the background once `interval` has passed since the last
    /// read and takes a change someone else made. Never blocks.
    void poll(std::chrono::steady_clock::time_point now);
    /// Waits for a background read to finish and takes it.
    void finishPoll();

  private:
    /// Settles a background read and reads once if nothing is known yet, leaving the volume in
    /// `current`. Empty when the mixer answered, else why the change is refused.
    [[nodiscard]] std::string prepare(VolumeState& current);
    /// Takes `next` as the volume, when the mixer answered.
    void adopt(const std::optional<VolumeState>& next);

    std::unique_ptr<VolumeBackend> backend_;
    std::string followed_;
    observe::Observable<std::optional<VolumeState>> state_;
    // After everything its worker reads: an std::async future's destructor waits for it.
    std::future<std::optional<VolumeState>> reading_;
    std::chrono::steady_clock::time_point lastRead_{};
};

/// How often the mixer is read for changes made elsewhere.
inline constexpr std::chrono::milliseconds volumePollInterval{700};

} // namespace opensu::audio
