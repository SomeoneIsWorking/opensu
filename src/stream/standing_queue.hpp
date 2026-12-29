// standing_queue — how long datagrams wait in the link's queue, by how long each took from the
// host's clock to the guest's: the clocks' offset is the same in all, so what the quickest of the
// last few took over the quickest of the last minute is the queue that stands there. One held up on
// the way does not count. Pure state with the time passed in.
#pragma once

#include <cstdint>

#include <deque>

namespace opensu::stream {

class StandingQueue {
  public:
    /// A datagram heard at `atUs` took `tookUs` by the two clocks as they are.
    void took(std::uint64_t atUs, std::int64_t tookUs);
    /// The queue now, 0 before anything was heard.
    [[nodiscard]] std::uint32_t us() const;

  private:
    struct Took {
        std::uint64_t atUs{0};
        std::int64_t us{0};
    };
    std::deque<Took> took_;
};

} // namespace opensu::stream
