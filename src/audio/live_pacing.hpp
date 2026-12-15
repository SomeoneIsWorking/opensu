// live_pacing — how live sound keeps up with packets that come unevenly: how much it holds before
// playing (the target: the longest gap between packets of the last two minutes, plus a device
// pull),
// how fast it plays to stay near that (within 1% either way, so neither clock's drift nor a burst
// piles up), when the queue is so far behind that it is dropped, and the gaps between packets,
// counted for the session's log line. Pure; `LiveSound` acts on it.
#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace opensu::audio {

class LivePacing {
  public:
    using Clock = std::chrono::steady_clock;
    using Ms = std::chrono::duration<double, std::milli>;

    /// The least and most the target asks to hold, and where it starts.
    static constexpr Ms floor{40};
    static constexpr Ms ceiling{300};
    static constexpr Ms start{50};
    /// How long a gap between packets keeps the target up, counted in slots of `slotLength`.
    static constexpr std::chrono::seconds slotLength{10};
    static constexpr std::size_t slots = 12;
    /// Held over the longest gap: about one pull of a playback device (the Ally's takes 21 ms).
    static constexpr Ms slack{25};

    /// What a packet's arrival asks of the queue, `queued` being what it held just before.
    struct Arrival {
        /// The queue is far behind now: drop it and hold again.
        bool drop{false};
        /// The queue ran dry or was dropped: hold this packet and those after it until `releases`.
        bool hold{false};
    };

    [[nodiscard]] Arrival arrive(Clock::time_point now, Ms queued);
    /// Whether what is held now fills the target; if so the caller queues it and calls `started`.
    [[nodiscard]] bool releases(Ms held) const {
        return held >= target_;
    }
    void started();
    [[nodiscard]] bool playing() const {
        return playing_;
    }
    /// The rate to play at: above 1 when the queue sits deeper than the target.
    [[nodiscard]] double rate() const {
        return rate_;
    }
    [[nodiscard]] Ms target() const {
        return target_;
    }
    [[nodiscard]] int dry() const {
        return dry_;
    }
    [[nodiscard]] int dropped() const {
        return dropped_;
    }
    /// "ran dry N times and dropped M times, holding T ms at the end; packets came G apart (p50
    /// …)".
    [[nodiscard]] std::string summary() const;

  private:
    [[nodiscard]] Ms dropPast() const;
    void rememberGap(Clock::time_point now, Ms gap);
    [[nodiscard]] long gapAt(double fraction) const;

    Ms target_{start};
    bool playing_{false};
    double rate_{1.0};
    std::optional<double> depthMs_;
    /// The longest gap in each of the last `slots` slots, and the slot `now` was last in.
    std::array<Ms, slots> longestGaps_{};
    std::optional<std::int64_t> slot_;
    std::optional<Clock::time_point> lastArrival_;
    int dry_{0};
    int dropped_{0};
    /// Gaps between packets, by whole milliseconds; the last bucket holds the second and longer.
    std::array<long, 1001> gaps_{};
    long gapCount_{0};
};

} // namespace opensu::audio
