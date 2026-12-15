// live_sound — sound made as it plays (a remote game's), fed into a stream of its own on the
// shell's playback device. Packets come unevenly: `LivePacing` decides how much it holds before
// playing, the rate it plays at and when it drops a queue far behind. Each pause between packets
// longer than `pauseLogged` is logged with when it came, and the session's pacing at the end.
#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <SDL3/SDL_audio.h>

#include "live_pacing.hpp"

namespace opensu::audio {

class LiveSound {
  public:
    /// The shortest pause between packets that is logged.
    static constexpr std::chrono::milliseconds pauseLogged{30};

    /// Interleaved float samples at `rate` with `channels` played on `device`, kept open while
    /// `hold` lives; throws `std::runtime_error` when SDL cannot route them.
    LiveSound(SDL_AudioDeviceID device, int rate, int channels,
              std::shared_ptr<const void> hold = {});
    /// Logs the session's pacing: how often it ran dry or dropped sound, and the packets' gaps.
    ~LiveSound();
    LiveSound(const LiveSound&) = delete;
    LiveSound& operator=(const LiveSound&) = delete;
    LiveSound(LiveSound&&) = delete;
    LiveSound& operator=(LiveSound&&) = delete;

    /// Queues `samples` to play next. One thread at a time.
    void feed(std::span<const float> samples);

  private:
    [[nodiscard]] LivePacing::Ms lengthOf(std::size_t samples) const;

    std::shared_ptr<const void> hold_;
    SDL_AudioStream* stream_{nullptr};
    int rate_{0};
    int channels_{0};
    LivePacing pacing_;
    LivePacing::Clock::time_point opened_{LivePacing::Clock::now()};
    std::optional<LivePacing::Clock::time_point> lastPacket_;
    /// Sound waiting for the pacing's target to fill; it plays once it has.
    std::vector<float> held_;
};

} // namespace opensu::audio
