#include "vblank_clock.hpp"

#include <algorithm>
#include <cmath>

namespace opensu::display {
namespace {

/// Presents whose waits place the vblanks: a watching thread wakes late, never early, so the
/// earliest of about a second is the nearest to its vblank.
constexpr std::size_t waitsKept = 64;
/// How much of the way the vblanks move at once when the earliest of the waits is later than them.
constexpr double laterShare = 1.0 / 16.0;
/// Off the vblanks by more than this share of a refresh, the display's own moved.
constexpr double movedShare = 0.25;
/// Presents seen longer ago than this say nothing of now.
constexpr double staleNs = 0.5e9;
/// How far from the time asked, in refreshes, the vblank given may be before the lead changes.
constexpr double mostAhead = 0.25;
constexpr double mostBehind = 1.75;
/// What a draw and the compositor need before a vblank, and how much more a picture must have once
/// one was too near: in nanoseconds, and at most this share of a refresh.
constexpr double drawNeedNs = 4e6;
constexpr double drawNeedShare = 0.4;
constexpr double nearBandNs = 2e6;
constexpr double nearBandShare = 0.2;

double nanosecondsOf(VblankClock::Time time) {
    return static_cast<double>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(time.time_since_epoch()).count());
}

VblankClock::Time timeOf(double nanoseconds) {
    return VblankClock::Time{std::chrono::duration_cast<VblankClock::Time::duration>(
        std::chrono::nanoseconds{std::llround(nanoseconds)})};
}

/// How much later than the vblanks through `vblank` the time `at` is, below zero for earlier.
double offset(double at, double vblank, double refresh) {
    return std::remainder(at - vblank, refresh);
}

} // namespace

void VblankClock::shown(std::uint64_t number, Time at, Nanoseconds refresh) {
    if (seen_ && number == seen_->number) {
        return;
    }
    const double seenAt = nanosecondsOf(at);
    const auto every = static_cast<double>(refresh.count());
    double vblank = seenAt;
    if (seen_ && number > seen_->number && seenAt - seen_->atNs < staleNs) {
        const double late = offset(seenAt, seen_->atNs, every);
        if (std::abs(late) < movedShare * every) {
            vblank -= late;
        } else {
            waits_.clear();
        }
    } else {
        waits_.clear();
    }
    waits_.push_back(seenAt);
    if (waits_.size() > waitsKept) {
        waits_.pop_front();
    }
    double earliest = movedShare * every;
    for (const double wait : waits_) {
        earliest = std::min(earliest, offset(wait, vblank, every));
    }
    vblank += earliest > 0 ? earliest * laterShare : earliest;
    seen_ = Seen{.number = number, .atNs = vblank};
    std::erase_if(missed_, [number](const Missed& missed) {
        return missed.number <= number;
    });
}

VblankClock::Time VblankClock::vblankOf(std::uint64_t number, Time now, Nanoseconds refresh) {
    const double nowNs = nanosecondsOf(now);
    const auto refreshNs = static_cast<double>(refresh.count());
    if (!seen_ || number <= seen_->number || nowNs - seen_->atNs > staleNs) {
        missed_.clear();
        given_ = std::max(given_, now);
        return given_;
    }
    double due = seen_->atNs + (static_cast<double>(number - seen_->number) * refreshNs);
    for (const Missed& missed : missed_) {
        due += missed.refreshes * refreshNs;
    }
    if (due < nowNs) {
        const double refreshes = std::ceil((nowNs - due) / refreshNs);
        missed_.push_back({.number = number, .refreshes = refreshes});
        due += refreshes * refreshNs;
    }
    while (due - (lead_ * refreshNs) > nowNs + (mostAhead * refreshNs)) {
        ++lead_;
    }
    while (lead_ > 0 && due - (lead_ * refreshNs) < nowNs - (mostBehind * refreshNs)) {
        --lead_;
    }
    given_ = std::max(given_, timeOf(due - (lead_ * refreshNs)));
    return given_;
}

VblankClock::Time VblankClock::drawAt(Time due, Nanoseconds refresh) {
    const double dueNs = nanosecondsOf(due);
    const auto refreshNs = static_cast<double>(refresh.count());
    if (!seen_ || dueNs - seen_->atNs > staleNs) {
        near_ = false;
        return due;
    }
    const double vblank = seen_->atNs + (std::ceil((dueNs - seen_->atNs) / refreshNs) * refreshNs);
    const double need = std::min(drawNeedNs, drawNeedShare * refreshNs) +
                        (near_ ? std::min(nearBandNs, nearBandShare * refreshNs) : 0);
    near_ = vblank - dueNs < need;
    return near_ ? timeOf(vblank) : due;
}

VblankClock::Time VblankClock::nearest(Time planned, Nanoseconds refresh) const {
    const double plannedNs = nanosecondsOf(planned);
    if (!seen_ || plannedNs - seen_->atNs > staleNs) {
        return planned;
    }
    return timeOf(plannedNs - offset(plannedNs, seen_->atNs, static_cast<double>(refresh.count())));
}

} // namespace opensu::display
