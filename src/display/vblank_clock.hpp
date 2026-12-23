// vblank_clock — the vblank each of a window's presents is for, from when the display was seen
// showing earlier ones: a pass of the loop that runs late, or a present still in the queue, then
// moves no time. Frame generation paces its pictures by it (`frame_gen::PacedFrames::vblank`), and
// a stream's pictures are drawn clear of it (`drawAt`).
#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace opensu::display {

class VblankClock {
  public:
    using Time = std::chrono::steady_clock::time_point;
    using Nanoseconds = std::chrono::nanoseconds;

    /// Present `number` (counting up by one) was seen on screen at `at`, no earlier than its
    /// vblank, on a display refreshing every `refresh`.
    void shown(std::uint64_t number, Time at, Nanoseconds refresh);

    /// The vblank to choose the picture of present `number` by, asked for at `now`: a fixed count
    /// of refreshes before the one that shows it, so near `now`, and one refresh after the
    /// present before's unless that missed its own. `now` itself while no present was seen
    /// lately.
    [[nodiscard]] Time vblankOf(std::uint64_t number, Time now, Nanoseconds refresh);

    /// When to draw a picture due at `due`: then, or at the vblank after it when too little time
    /// is left to draw for that one, so that pictures due near the edge do not take turns making
    /// it and missing it. `due` itself while no present was seen lately.
    [[nodiscard]] Time drawAt(Time due, Nanoseconds refresh);

    /// The seen vblanks' nearest to `planned`, one worked out from an earlier estimate of them;
    /// `planned` itself while no present was seen lately.
    [[nodiscard]] Time nearest(Time planned, Nanoseconds refresh) const;

  private:
    struct Seen {
        std::uint64_t number{0};
        double atNs{0};
    };
    /// A present made too late for the vblank after the one before it, and by how many refreshes.
    struct Missed {
        std::uint64_t number{0};
        double refreshes{0};
    };

    std::optional<Seen> seen_;
    /// When the latest presents were seen, oldest first.
    std::deque<double> waits_;
    std::vector<Missed> missed_;
    /// Refreshes from the vblank given out to the one that shows the present.
    double lead_{1};
    /// The last picture `drawAt` was asked for was too near its vblank.
    bool near_{false};
    Time given_;
};

} // namespace opensu::display
