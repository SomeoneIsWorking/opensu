#include "standing_queue.hpp"

#include <algorithm>
#include <cstddef>

namespace opensu::stream {
namespace {

/// The datagrams the queue is read from, and how long the quickest is remembered: the clocks drift
/// apart by a few milliseconds in that time at most.
constexpr std::size_t judged = 3;
constexpr std::uint64_t keptUs = 60'000'000;

} // namespace

void StandingQueue::took(std::uint64_t atUs, std::int64_t tookUs) {
    took_.push_back(Took{.atUs = atUs, .us = tookUs});
    while (atUs - took_.front().atUs > keptUs) {
        took_.pop_front();
    }
}

std::uint32_t StandingQueue::us() const {
    if (took_.empty()) {
        return 0;
    }
    std::int64_t minute = took_.front().us;
    for (const Took& took : took_) {
        minute = std::min(minute, took.us);
    }
    std::int64_t now = took_.back().us;
    for (std::size_t i = took_.size() - std::min(judged, took_.size()); i < took_.size(); ++i) {
        now = std::min(now, took_[i].us);
    }
    return static_cast<std::uint32_t>(now - minute);
}

} // namespace opensu::stream
