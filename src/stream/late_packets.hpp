// late_packets — which of a batch of queued video packets the decoder skips as late. A PyroWave
// frame two newer ones have begun after: each of its frames decodes on its own, so the newer one
// shows instead. A hardware codec's packet queued longer than `queuedMostUs`: skipping it leaves
// the frames after it nothing to build on until the key frame the guest then asks for
// (`PredictedFrames`), so a decoder that fell behind jumps to the present instead of showing the
// past ever later. Pure, with the time passed in.
#pragma once

#include <cstdint>

namespace paintedwall::stream {

/// How long a hardware codec's packet may wait in the guest's queue: six frames at 60 a second.
inline constexpr std::uint64_t queuedMostUs = 100'000;

class LatePackets {
  public:
    /// For a batch whose newest frame is `newestFrame`, taken at `nowUs`.
    LatePackets(std::uint32_t newestFrame, std::uint64_t nowUs) noexcept
        : newest_{newestFrame}, now_{nowUs} {
    }

    /// Whether the packet of frame `frame`, received at `receivedUs`, is skipped; `intra` for a
    /// codec whose frames each decode alone (PyroWave).
    [[nodiscard]] bool late(std::uint32_t frame, bool intra, std::uint64_t receivedUs) const {
        if (intra) {
            return frame + 1 < newest_;
        }
        return receivedUs + queuedMostUs < now_;
    }

  private:
    std::uint32_t newest_;
    std::uint64_t now_;
};

} // namespace paintedwall::stream
