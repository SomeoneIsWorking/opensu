// Live sound's pacing against packet traces played through a model of the output: 10 ms packets
// drain at the pacing's rate, and a queue that empties between packets has run dry.
#include "live_pacing.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::audio::LivePacing;
using opensu::test::expect;
using Ms = LivePacing::Ms;

constexpr double packetMs = 10.0;

/// The output as `LiveSound` drives it: what is queued plays at the pacing's rate, what is held
/// waits.
struct Output {
    LivePacing pacing;
    double queuedMs{0};
    double heldMs{0};
    double nowMs{0};

    LivePacing::Clock::time_point at(double ms) const {
        return LivePacing::Clock::time_point{
            std::chrono::duration_cast<LivePacing::Clock::duration>(Ms{ms})};
    }

    void packetAt(double ms) {
        if (pacing.playing()) {
            queuedMs = std::max(0.0, queuedMs - (ms - nowMs) * pacing.rate());
        }
        nowMs = ms;
        const LivePacing::Arrival arrival = pacing.arrive(at(ms), Ms{queuedMs});
        if (arrival.drop) {
            queuedMs = 0;
        }
        if (pacing.playing()) {
            queuedMs += packetMs;
            return;
        }
        heldMs += packetMs;
        if (pacing.releases(Ms{heldMs})) {
            queuedMs += heldMs;
            heldMs = 0;
            pacing.started();
        }
    }
};

/// A link that holds packets back for `stallMs` once every `everyMs`, then lets them through at
/// once.
struct Stalls {
    int seconds;
    double everyMs;
    double stallMs;
};

/// Packets sent every 10 ms, as they arrive over `link`.
std::vector<double> arrivalsOver(Stalls link) {
    std::vector<double> arrivals;
    const int packets = link.seconds * 100;
    for (int packet = 0; packet < packets; ++packet) {
        const double sent = packet * packetMs;
        const double into = std::fmod(sent, link.everyMs);
        arrivals.push_back(into < link.stallMs ? sent - into + link.stallMs : sent);
    }
    return arrivals;
}

int dryBetween(const std::vector<double>& arrivals, double fromMs, double toMs, Output& output) {
    const int before = output.pacing.dry();
    for (const double ms : arrivals) {
        if (ms >= fromMs && ms < toMs) {
            output.packetAt(ms);
        }
    }
    return output.pacing.dry() - before;
}

void steadyPacketsNeverRunDry() {
    Output output;
    for (const double ms : arrivalsOver({.seconds = 120, .everyMs = 1000, .stallMs = 0})) {
        output.packetAt(ms);
    }
    expect(output.pacing.dry() == 0 && output.pacing.dropped() == 0, "even packets never run dry");
    expect(output.pacing.target() == LivePacing::floor,
           "a steady link shortens the hold to the floor");
}

void stallsGrowTheTargetUntilTheyStop() {
    // A link that stalls 120 ms three times a second, as the Mac's Wi-Fi did.
    Output output;
    const std::vector<double> arrivals =
        arrivalsOver({.seconds = 60, .everyMs = 333, .stallMs = 120});
    const int early = dryBetween(arrivals, 0, 5000, output);
    expect(early > 0, "the first stalls run the queue dry");
    const int late = dryBetween(arrivals, 5000, 60000, output);
    expect(late == 0, "once the hold covers the stall, nothing runs dry");
    expect(output.pacing.dropped() == 0, "a burst after a stall is played, not dropped");
    expect(output.pacing.target() >= Ms{100} && output.pacing.target() <= LivePacing::ceiling,
           "the hold grows to about the stall, within the ceiling");
}

void rareWifiGapsStopRunningDry() {
    // The Ally over 5 GHz Wi-Fi: a 130 ms gap every 20 s or so.
    Output output;
    for (const double ms : arrivalsOver({.seconds = 300, .everyMs = 20000, .stallMs = 130})) {
        output.packetAt(ms);
    }
    expect(output.pacing.dry() == 1, "only the first gap runs dry: the hold then covers the next");
    expect(output.pacing.dropped() == 0, "the burst after a gap is played, not dropped");
}

void theCeilingHolds() {
    Output output;
    for (const double ms : arrivalsOver({.seconds = 30, .everyMs = 1000, .stallMs = 600})) {
        output.packetAt(ms);
    }
    expect(output.pacing.target() == LivePacing::ceiling, "a stall past the ceiling stops at it");
}

void rateFollowsDepth() {
    Output output;
    output.packetAt(0);
    output.packetAt(10);
    output.packetAt(20);
    output.packetAt(30);
    expect(output.pacing.playing() && output.pacing.rate() == 1.0,
           "plays at 1 once the hold is filled");
    for (int i = 0; i < 200; ++i) {
        (void)output.pacing.arrive(output.at(50 + i), Ms{200});
    }
    expect(output.pacing.rate() > 1.0 && output.pacing.rate() <= 1.01,
           "a deep queue plays faster, at most 1%");
    for (int i = 0; i < 200; ++i) {
        (void)output.pacing.arrive(output.at(300 + i), Ms{5});
    }
    expect(output.pacing.rate() < 1.0 && output.pacing.rate() >= 0.99,
           "a shallow one slower, at most 1%");
}

void farBehindIsDropped() {
    Output output;
    for (int i = 0; i < 5; ++i) {
        output.packetAt(i * 10.0);
    }
    const LivePacing::Arrival arrival = output.pacing.arrive(output.at(60), Ms{600});
    expect(arrival.drop && arrival.hold && output.pacing.dropped() == 1,
           "past four targets the queue goes");
    expect(!output.pacing.arrive(output.at(70), Ms{0}).drop, "holding again, nothing more to drop");
}

void summaryCountsGaps() {
    Output output;
    for (const double ms : arrivalsOver({.seconds = 10, .everyMs = 1000, .stallMs = 100})) {
        output.packetAt(ms);
    }
    const std::string summary = output.pacing.summary();
    // The last packet before a stall came 10 ms before it began.
    expect(summary.find("longest 110 ms apart") != std::string::npos,
           "the longest gap is the stall");
    expect(summary.find("p50 10 ms") != std::string::npos, "most packets are 10 ms apart");
    expect(summary.find("9 over 50 ms") != std::string::npos,
           "one stall a second, the first before any packet");
}

} // namespace

int main() try {
    steadyPacketsNeverRunDry();
    stallsGrowTheTargetUntilTheyStop();
    rareWifiGapsStopRunningDry();
    theCeilingHolds();
    rateFollowsDepth();
    farBehindIsDropped();
    summaryCountsGaps();
    std::printf("live_pacing: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
