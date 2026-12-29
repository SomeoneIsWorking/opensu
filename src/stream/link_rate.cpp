#include "link_rate.hpp"

#include <algorithm>
#include <cmath>
#include <format>

#include "lucent/log.h"

namespace opensu::stream {
namespace {

constexpr double microsPerSecond = 1e6;
constexpr double bitsPerByte = 8;

/// The opening probe: a little over PyroWave's top, for 300 ms; nothing is coded yet.
constexpr std::uint64_t openingRate = pyroWaveTop + pyroWaveTop / 10;
constexpr std::uint64_t openingUs = 300'000;
/// A later probe, on a hardware codec: from the plan's rate up to PyroWave's floor with its share
/// and a little room over two seconds, held for 200 ms. Ramping, as BBR's bandwidth probe does,
/// lets the queue grow slowly enough past the link's rate to be heard before it overflows.
constexpr double pyroWaveShare = 0.8;
constexpr double hardwareShare = 0.6;
constexpr auto laterRate = static_cast<std::uint64_t>(pyroWaveFloor / pyroWaveShare * 1.05);
constexpr std::uint64_t laterRampUs = 2'000'000;
constexpr std::uint64_t laterHoldUs = 200'000;
/// A later probe stops when its datagrams met a queue this much longer than its quickest did: well
/// short of a shallow queue, which each video frame's burst already half fills.
constexpr std::uint32_t queueGrownUs = 2'000;
/// How long the guest's report of a probe may take after its last datagram went.
constexpr std::uint64_t probeAnswerUs = 400'000;
/// The first wait for another probe on a hardware codec, and the longest it grows to.
constexpr std::uint64_t firstProbeGapUs = 10'000'000;
constexpr std::uint64_t longestProbeGapUs = 20'000'000;
/// The reports a judgement spans, and how long a new plan settles before the next one.
constexpr std::uint64_t windowUs = 1'000'000;
constexpr std::uint64_t settleUs = 1'500'000;
/// Datagrams too few to judge a window by.
constexpr std::uint64_t fewestJudged = 30;
/// A probe that lost less than this passed; a window that lost more is over what the link carries,
/// and one that lost less than `quiet` may code more. A hardware codec decodes nothing from a loss
/// to the next key frame, so it stands far less, and a later probe stops at its line.
constexpr double probeLoss = 0.02;
constexpr double overLoss = 0.05;
constexpr double quiet = 0.01;
// Parity mends a Wi-Fi's steady loss, which a lower rate would not cure.
constexpr double hardwareOverLoss = 0.05;
constexpr double hardwareQuiet = 0.02;
constexpr double pyroWaveRaise = 1.25;
constexpr double hardwareRaise = 1.35;
/// How long a hardware rate stands before a raise: a new rate reopens the encoder on a key frame.
constexpr std::uint64_t hardwareRaiseGapUs = 10'000'000;
/// The lossy windows in a row a hardware rate stands: a Wi-Fi scan loses a second or two at any
/// rate, and a new rate reopens the encoder on a key frame.
constexpr int hardwareLossyWindows = 3;
/// A hardware codec's rate after a lossy window. What it delivered says nothing of the link: a calm
/// picture sends far less than the plan allows.
constexpr double hardwareBackOff = 0.75;
/// A cut that left this much of the loss was for nothing. On a full link a quarter less sent leaves
/// at most this share, unless over `fullLoss` was lost.
constexpr double lossKept = 0.7;
/// The share of the most a failed probe saw delivered that a raise reaches: a Wi-Fi link's own
/// wobble loses frames just under its full rate.
constexpr double ceilingShare = 0.8;
/// A hardware codec's windows losing more than this are a full link, not a calm picture's noise:
/// the rate falls to what arrived.
constexpr double fullLoss = 0.5;
/// A hardware codec sending this share of its plan in a lossy window filled the link, so what
/// arrived is what it carries; a calm picture sends less and says nothing of the link.
constexpr double filledShare = 0.9;
/// How long a ceiling stands without being found again, so a link that got faster is tried.
constexpr std::uint64_t ceilingKeptUs = 60'000'000;

/// Over the internet: the opening ramp, to what the hardware codecs' top needs, and the queue it
/// stops at, past the jitter of a home's Wi-Fi.
constexpr std::uint64_t internetOpeningFrom = 1'000'000;
constexpr auto internetOpeningTo = static_cast<std::uint64_t>(hardwareTop / hardwareShare);
constexpr std::uint64_t internetRampUs = 2'500'000;
constexpr std::uint64_t internetHoldUs = 100'000;
constexpr std::uint32_t internetQueueGrownUs = 15'000;
/// The reports what a full link delivers is taken from.
constexpr std::uint64_t fullSpanUs = 200'000;
/// A queue this long that stands lowers the rate, and one longer than `queueQuietUs` keeps it from
/// rising. A new rate has this long to drain it.
constexpr std::uint32_t queueStandsUs = 25'000;
constexpr std::uint32_t queueQuietUs = 10'000;
constexpr std::uint64_t queueSettleUs = 1'000'000;
/// A slow home upload carries less than the LAN's least rate.
constexpr std::uint64_t internetFloor = 1'000'000;
constexpr double queueBackOff = 0.8;
/// Small, so a raise past what the line carries fills its queue slowly.
constexpr double internetRaise = 1.15;

double megabits(double bitsPerSecond) {
    return bitsPerSecond / 1e6;
}

/// Of the datagrams the guest heard between two reports, the share lost.
double lostBetween(const wire::Report& from, const wire::Report& to) {
    const std::uint64_t sent = to.newest - from.newest;
    const std::uint64_t received = to.datagrams - from.datagrams;
    if (sent == 0) {
        return 0;
    }
    return 1.0 - std::min<double>(static_cast<double>(received), static_cast<double>(sent)) /
                     static_cast<double>(sent);
}

/// What the link delivered between a report heard at `fromUs` and one heard at `toUs`.
double deliveredBetween(const wire::Report& from, std::uint64_t fromUs, const wire::Report& to,
                        std::uint64_t toUs) {
    if (toUs <= fromUs) {
        return 0;
    }
    return static_cast<double>(to.bytes - from.bytes) * bitsPerByte * microsPerSecond /
           static_cast<double>(toUs - fromUs);
}

} // namespace

std::uint64_t LinkRate::leastRate() const noexcept {
    return way_ == LinkWay::Internet ? internetFloor : hardwareFloor;
}

LinkRate::LinkRate(VideoCodecs encoders, LinkWay way)
    : encoders_{encoders}, way_{way}, probeGapUs_{firstProbeGapUs} {
}

void LinkRate::startBurst(Burst burst) {
    burst.number = ++bursts_;
    burst_ = burst;
    heard_.clear();
}

double LinkRate::rateAt(const Burst& burst, std::uint64_t elapsedUs) {
    const auto to = static_cast<double>(burst.toBps);
    if (elapsedUs >= burst.rampUs || burst.fromBps >= burst.toBps) {
        return to;
    }
    const auto from = static_cast<double>(std::max<std::uint64_t>(burst.fromBps, 1));
    return from *
           std::pow(to / from, static_cast<double>(elapsedUs) / static_cast<double>(burst.rampUs));
}

LinkRate::Burst LinkRate::openingBurst(std::uint64_t nowUs) const {
    const bool ramps = way_ == LinkWay::Internet;
    return Burst{.number = 0,
                 .startUs = nowUs,
                 .fromBps = ramps ? internetOpeningFrom : openingRate,
                 .toBps = ramps ? internetOpeningTo : openingRate,
                 .rampUs = ramps ? internetRampUs : 0,
                 .holdUs = ramps ? internetHoldUs : openingUs,
                 .watched = ramps,
                 .sent = 0,
                 .over = false,
                 .heard = false,
                 .first = std::nullopt,
                 .firstUs = 0};
}

std::optional<LinkRate::Probing> LinkRate::probe(std::uint64_t nowUs) {
    if (!plan_ && !burst_) {
        startBurst(openingBurst(nowUs));
    } else if (way_ == LinkWay::Lan && plan_ && plan_->codec != VideoCodec::PyroWave &&
               (!burst_ || burst_->heard) && nowUs >= nextProbeUs_ &&
               holds(encoders_, VideoCodec::PyroWave) && holds(decoders_, VideoCodec::PyroWave)) {
        startBurst(Burst{.number = 0,
                         .startUs = nowUs,
                         .fromBps = plan_->bitsPerSecond,
                         .toBps = laterRate,
                         .rampUs = laterRampUs,
                         .holdUs = laterHoldUs,
                         .watched = true,
                         .sent = 0,
                         .over = false,
                         .heard = false,
                         .first = std::nullopt,
                         .firstUs = 0});
    }
    if (!burst_ || burst_->over) {
        return std::nullopt;
    }
    Burst& burst = *burst_;
    const std::uint64_t elapsed = nowUs - std::min(nowUs, burst.startUs);
    if (elapsed >= burst.rampUs + burst.holdUs) {
        burst.over = true;
        return std::nullopt;
    }
    return Probing{.burst = burst.number,
                   .bitsPerSecond = static_cast<std::uint64_t>(rateAt(burst, elapsed)),
                   .sent = burst.sent};
}

void LinkRate::probed(std::uint32_t burst, std::uint32_t count) {
    if (burst_ && burst_->number == burst) {
        burst_->sent += count;
    }
}

void LinkRate::report(const wire::Report& report, std::uint64_t nowUs) {
    decoders_ = report.decoders;
    if (plan_ && !holds(decoders_, plan_->codec)) {
        choose(capacity_, nowUs, "the guest stopped decoding it");
    }
    heard_.push_back(Heard{.atUs = nowUs, .report = report});
    while (heard_.size() > 1 && nowUs - heard_.front().atUs > 2 * windowUs) {
        heard_.pop_front();
    }
    if (burst_ && !burst_->heard) {
        Burst& burst = *burst_;
        if (burst.watched && report.probeBurst == burst.number && watch(burst, report, nowUs)) {
            return;
        }
        if (!burst.over) {
            return;
        }
        const std::uint64_t endUs = burst.startUs + burst.rampUs + burst.holdUs;
        const bool answered =
            report.probeBurst == burst.number && report.probeDatagrams >= burst.sent;
        if (answered || nowUs - std::min(nowUs, endUs) >= probeAnswerUs) {
            probeHeard(burst, report, nowUs);
        }
        return;
    }
    judge(nowUs);
}

bool LinkRate::watch(Burst& burst, const wire::Report& report, std::uint64_t nowUs) {
    if (!burst.first) {
        burst.first = report;
        burst.firstUs = nowUs;
        return false;
    }
    const double lost = lostBetween(*burst.first, report);
    const bool lossy =
        report.newest - burst.first->newest >= fewestJudged && lost > hardwareOverLoss;
    const std::uint32_t grownUs = way_ == LinkWay::Internet ? internetQueueGrownUs : queueGrownUs;
    if (report.probeQueueUs < grownUs && !lossy) {
        return false;
    }
    burst.over = true;
    burst.heard = true;
    loss_ = lost;
    deliveredBps_ = plan_ ? deliveredBetween(*burst.first, burst.firstUs, report, nowUs)
                          : deliveredLast(fullSpanUs);
    heard_.clear();
    lucent::info("stream",
                 "probe {} stopped at {:.0f} Mbit/s: its queue grew {:.1f} ms, {:.1f}% lost, "
                 "{:.0f} Mbit/s delivered",
                 burst.number, megabits(rateAt(burst, nowUs - std::min(nowUs, burst.startUs))),
                 static_cast<double>(report.probeQueueUs) / 1000, lost * 100,
                 megabits(deliveredBps_));
    if (plan_) {
        probeFailed(nowUs);
    } else {
        filled(nowUs);
        choose(deliveredBps_, nowUs, "the opening probe");
    }
    return true;
}

double LinkRate::deliveredLast(std::uint64_t spanUs) const {
    const Heard& last = heard_.back();
    const auto from = std::ranges::find_if(heard_, [&last, spanUs](const Heard& heard) {
        return last.atUs - heard.atUs <= spanUs;
    });
    return deliveredBetween(from->report, from->atUs, last.report, last.atUs);
}

bool LinkRate::drain(std::uint64_t nowUs) {
    if (way_ != LinkWay::Internet || !plan_ || heard_.size() < 2 ||
        heard_.back().report.queueUs.value_or(0) < queueStandsUs) {
        return false;
    }
    if (nowUs - changedUs_ < queueSettleUs) {
        return true;
    }
    deliveredBps_ = deliveredLast(windowUs);
    LinkPlan next = plan_.value();
    const auto planned = static_cast<double>(next.bitsPerSecond);
    if (deliveredBps_ >= planned * filledShare) {
        // What was found before may be more than the line carries now.
        ceilingBps_.reset();
        filled(nowUs);
    }
    next.bitsPerSecond = std::max(leastRate(), static_cast<std::uint64_t>(planned * queueBackOff));
    cut_.reset();
    adopt(next, nowUs, "a queue stood on the link");
    return true;
}

void LinkRate::filled(std::uint64_t nowUs) {
    ceilingBps_ = std::max(ceilingBps_.value_or(0), deliveredBps_);
    ceilingUs_ = nowUs;
}

void LinkRate::probeFailed(std::uint64_t nowUs) {
    filled(nowUs);
    probeGapUs_ = std::min(2 * probeGapUs_, longestProbeGapUs);
    nextProbeUs_ = nowUs + probeGapUs_;
}

void LinkRate::probeHeard(Burst& burst, const wire::Report& report, std::uint64_t nowUs) {
    burst.heard = true;
    heard_.clear();
    const std::uint32_t received = report.probeBurst == burst.number ? report.probeDatagrams : 0;
    const double sent = std::max<double>(burst.sent, 1);
    loss_ = 1.0 - std::min<double>(received, sent) / sent;
    // The opening probe is all that is sent; a later one shares the link with the video.
    deliveredBps_ = burst.first
                        ? deliveredBetween(*burst.first, burst.firstUs, report, nowUs)
                        : static_cast<double>(received) *
                              static_cast<double>(probeDatagramBytes(way_)) * bitsPerByte *
                              microsPerSecond / static_cast<double>(burst.holdUs + burst.rampUs);
    const bool passed = loss_ < probeLoss;
    lucent::info("stream", "probe {} up to {:.0f} Mbit/s: {} of {} came, {:.0f} Mbit/s delivered",
                 burst.number, megabits(static_cast<double>(burst.toBps)), received, burst.sent,
                 megabits(deliveredBps_));
    if (!plan_) {
        choose(passed ? std::max(deliveredBps_, static_cast<double>(burst.toBps)) : deliveredBps_,
               nowUs, "the opening probe");
        return;
    }
    if (passed) {
        ceilingBps_.reset();
        probeGapUs_ = firstProbeGapUs;
        choose(static_cast<double>(burst.toBps), nowUs, "a probe passed");
        return;
    }
    probeFailed(nowUs);
}

void LinkRate::backOff(std::uint64_t nowUs) {
    const double loss = lossySum_ / lossyWindows_;
    lossyWindows_ = 0;
    lossySum_ = 0;
    LinkPlan next = plan_.value();
    if (cut_ && loss <= fullLoss && loss >= cut_->loss * lossKept) {
        next.bitsPerSecond = cut_->fromBps;
        steadyLoss_ = std::max(loss, cut_->loss);
        cut_.reset();
        // What arrived was no measure of a full link.
        ceilingBps_.reset();
        lucent::info("stream", "the link loses {:.1f}% at any rate", steadyLoss_ * 100);
        adopt(next, nowUs, "a lower rate lost as much");
        return;
    }
    cut_ = Cut{.fromBps = next.bitsPerSecond, .loss = loss};
    double rate = static_cast<double>(next.bitsPerSecond) * hardwareBackOff;
    if (loss_ > fullLoss) {
        rate = std::min(rate, deliveredBps_ * ceilingShare);
    }
    next.bitsPerSecond = std::max(leastRate(), static_cast<std::uint64_t>(rate));
    adopt(next, nowUs, "the link lost frames");
}

void LinkRate::judge(std::uint64_t nowUs) {
    if (drain(nowUs)) {
        return;
    }
    if (!plan_ || heard_.size() < 2 || nowUs - changedUs_ < settleUs) {
        return;
    }
    const Heard& last = heard_.back();
    const auto from = std::ranges::find_if(heard_, [&last](const Heard& heard) {
        return last.atUs - heard.atUs <= 2 * windowUs;
    });
    if (last.atUs - from->atUs < windowUs) {
        return;
    }
    if (last.report.newest - from->report.newest < fewestJudged) {
        return;
    }
    loss_ = lostBetween(from->report, last.report);
    deliveredBps_ = deliveredBetween(from->report, from->atUs, last.report, last.atUs);
    heard_.erase(heard_.begin(), heard_.end() - 1);
    const bool pyroWave = plan_->codec == VideoCodec::PyroWave;
    const bool lossy = loss_ > (pyroWave ? overLoss : hardwareOverLoss + steadyLoss_);
    lossyWindows_ = lossy ? lossyWindows_ + 1 : 0;
    lossySum_ = lossy ? lossySum_ + loss_ : 0;
    if (lossyWindows_ > 0 && !pyroWave && loss_ < 1 &&
        deliveredBps_ / (1 - loss_) >= static_cast<double>(plan_->bitsPerSecond) * filledShare) {
        filled(nowUs);
    }
    if (lossyWindows_ > 0) {
        if (pyroWave) {
            choose(deliveredBps_, nowUs, "the link lost frames");
        } else if (lossyWindows_ >= hardwareLossyWindows) {
            backOff(nowUs);
        }
        return;
    }
    if (loss_ < hardwareQuiet) {
        steadyLoss_ = 0;
        cut_.reset();
    }
    if (loss_ >= (pyroWave ? quiet : hardwareQuiet + steadyLoss_)) {
        return;
    }
    if (last.report.queueUs.value_or(0) > queueQuietUs) {
        return;
    }
    LinkPlan raised = plan_.value();
    std::uint64_t top = pyroWave ? pyroWaveTop : hardwareTop;
    if (ceilingBps_ && nowUs - ceilingUs_ >= ceilingKeptUs) {
        ceilingBps_.reset();
    }
    if (ceilingBps_) {
        top = std::min(top, static_cast<std::uint64_t>(*ceilingBps_ * ceilingShare));
    }
    if (raised.bitsPerSecond >= top || (!pyroWave && nowUs - changedUs_ < hardwareRaiseGapUs)) {
        return;
    }
    const double raise = pyroWave                    ? pyroWaveRaise
                         : way_ == LinkWay::Internet ? internetRaise
                                                     : hardwareRaise;
    raised.bitsPerSecond = std::min(
        top, static_cast<std::uint64_t>(static_cast<double>(raised.bitsPerSecond) * raise));
    cut_.reset();
    adopt(raised, nowUs, "the link kept up");
}

std::optional<VideoCodec> LinkRate::hardware() const {
    for (const VideoCodec codec : hardwareCodecs) {
        if (holds(encoders_, codec) && holds(decoders_, codec)) {
            return codec;
        }
    }
    return std::nullopt;
}

void LinkRate::choose(double capacity, std::uint64_t nowUs, const char* why) {
    capacity_ = capacity;
    const bool pyroWave =
        holds(encoders_, VideoCodec::PyroWave) && holds(decoders_, VideoCodec::PyroWave);
    const std::optional<VideoCodec> fallback = hardware();
    const auto share = [capacity](double part, std::uint64_t least, std::uint64_t most) {
        return std::clamp(static_cast<std::uint64_t>(capacity * part), least, most);
    };
    const bool wide =
        way_ == LinkWay::Lan && capacity * pyroWaveShare >= static_cast<double>(pyroWaveFloor);
    if (pyroWave && (wide || !fallback)) {
        if (!fallback && capacity * pyroWaveShare < static_cast<double>(pyroWaveFloor)) {
            lucent::warn("stream",
                         "the link carries {:.0f} Mbit/s, too little for PyroWave, and "
                         "no hardware codec both ends have",
                         megabits(capacity));
        }
        adopt(LinkPlan{VideoCodec::PyroWave, share(pyroWaveShare, leastRate(), pyroWaveTop)}, nowUs,
              why);
        return;
    }
    if (fallback) {
        nextProbeUs_ = nowUs + probeGapUs_;
        adopt(LinkPlan{*fallback, share(hardwareShare, leastRate(), hardwareTop)}, nowUs, why);
        return;
    }
    lucent::warn("stream", "no video codec both ends have (host {:#x}, guest {:#x})", encoders_,
                 decoders_);
    noCodec_ = true;
    plan_.reset();
}

void LinkRate::adopt(LinkPlan plan, std::uint64_t nowUs, const char* why) {
    changedUs_ = nowUs;
    heard_.clear();
    if (plan_ == plan) {
        return;
    }
    if (plan_ && plan_->codec != plan.codec) {
        ++switches_;
    }
    lucent::info("stream", "coding with {} at {:.1f} Mbit/s: {}", nameOf(plan.codec),
                 megabits(static_cast<double>(plan.bitsPerSecond)), why);
    plan_ = plan;
}

void LinkRate::refuse(VideoCodec codec) {
    encoders_ = without(encoders_, codec);
    choose(capacity_, changedUs_, "a codec could not open");
}

std::string LinkRate::summary() const {
    if (!plan_) {
        return std::format("codec=none probes={}", bursts_);
    }
    return std::format("codec={} rate={:.1f} delivered={:.1f} loss={:.1f}% switches={} probes={}",
                       nameOf(plan_->codec), megabits(static_cast<double>(plan_->bitsPerSecond)),
                       megabits(deliveredBps_), loss_ * 100, switches_, bursts_);
}

} // namespace opensu::stream
