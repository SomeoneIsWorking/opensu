#include "host_stream.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <utility>
#include <vector>

#include "lucent/log.h"
#include "secrets/secret.hpp"

namespace opensu::stream {
namespace {

using Clock = std::chrono::steady_clock;

/// How long the guest may stay silent before the session is over; it pings five times a second.
constexpr std::chrono::seconds quietLimit{5};
/// How long the guest has to send its first datagram.
constexpr std::chrono::seconds joinLimit{20};
constexpr std::chrono::milliseconds readWait{100};
/// How often a guest whose address is known is sent to until it is heard.
constexpr std::chrono::milliseconds reachEvery{200};
/// An End is sent this many times, so one lost datagram does not leave the guest waiting.
constexpr int endRepeats = 3;
/// How often the pacer looks for a probe to start when nothing else wakes it.
constexpr std::chrono::milliseconds probeIdle{20};
/// What the pacer sends video at, over the plan's rate.
constexpr double paceOverRate = 2.0;
/// How far over its reserve the bucket fills, so probe datagrams still go when the pacer wakes
/// late.
std::size_t padRoom(LinkWay way) {
    return 4 * probeDatagramBytes(way);
}

/// A video payload as it crosses the link: sealed.
std::size_t sealedBytes(const std::string& payload) {
    return payload.size() + sealOverhead;
}

/// The datagram bytes of one frame at `bitsPerSecond` on `way`, its headers and seals counted.
double frameDatagramBytes(std::uint64_t bitsPerSecond, LinkWay way) {
    const double coded = static_cast<double>(bitsPerSecond) / 8 / videoFramesPerSecond;
    const double packets = std::ceil(coded / static_cast<double>(videoPacketBytes(way)));
    return coded + packets * static_cast<double>(wire::videoHeaderBytes + sealOverhead);
}

} // namespace

HostStream::HostStream(Setup setup)
    : setup_{std::move(setup)}, socket_{setup_.port}, opener_{setup_.keys.guest},
      seal_{setup_.keys.host}, link_{setup_.encoders, setup_.way},
      reserve_{probeDatagramBytes(setup_.way)} {
    secrets::wipeBytes(setup_.keys.host.data(), setup_.keys.host.size());
    secrets::wipeBytes(setup_.keys.guest.data(), setup_.keys.guest.size());
    pacer_.set(0, static_cast<double>(reserve_ + padRoom(setup_.way)));
    receiver_ = std::jthread{[this](const std::stop_token& stop) {
        receive(stop);
    }};
    sender_ = std::jthread{[this](const std::stop_token& stop) {
        pace(stop);
    }};
}

HostStream::~HostStream() {
    sender_.request_stop();
    receiver_.request_stop();
    if (sender_.joinable()) {
        sender_.join();
    }
    if (receiver_.joinable()) {
        receiver_.join();
    }
}

std::optional<LinkPlan> HostStream::plan() const {
    const std::lock_guard lock{linkMutex_};
    return link_.plan();
}

PictureSize HostStream::shownIn() const {
    const std::lock_guard lock{linkMutex_};
    return shownIn_;
}

void HostStream::refuse(VideoCodec codec) {
    const std::lock_guard lock{linkMutex_};
    link_.refuse(codec);
}

std::string HostStream::linkSummary() const {
    std::string summary;
    {
        const std::lock_guard lock{linkMutex_};
        summary = link_.summary();
    }
    const std::lock_guard lock{paceMutex_};
    return summary + " paced=" + std::to_string(paced_) + "/" + std::to_string(videoSent_);
}

void HostStream::pace(const std::stop_token& stop) {
    std::uint32_t padded = 0;
    std::uint32_t paddedBurst = 0;
    while (!stop.stop_requested() && !over()) {
        std::optional<LinkRate::Probing> probing;
        if (joined_) {
            const std::lock_guard lock{linkMutex_};
            link_.probed(paddedBurst, padded);
            probing = link_.probe(wire::nowMicros());
        }
        std::unique_lock lock{paceMutex_};
        const std::uint64_t nowUs = wire::nowMicros();
        probing_ = probing;
        tune(nowUs);
        sendDue(nowUs);
        padded = pad(nowUs);
        paddedBurst = probing ? probing->burst : 0;
        std::chrono::microseconds wait = probeIdle;
        if (const std::optional<std::uint64_t> nextUs = drainCap()) {
            const std::uint64_t now = wire::nowMicros();
            wait = std::min(wait, std::chrono::microseconds{std::max<std::uint64_t>(
                                      *nextUs > now ? *nextUs - now : 0, 1)});
        }
        if (!waiting_.empty()) {
            const std::uint64_t dueUs = pacer_.waitUs(sealedBytes(waiting_.front()), nowUs);
            wait = std::min(wait, std::chrono::microseconds{std::max<std::uint64_t>(dueUs, 1)});
        } else if (probing_) {
            const std::uint64_t dueUs =
                pacer_.waitUs(reserve_ + probeDatagramBytes(setup_.way), nowUs);
            wait = std::min(wait, std::chrono::microseconds{std::max<std::uint64_t>(dueUs, 1)});
        }
        paceWake_.wait_for(lock, stop, wait, [this] {
            return queued_;
        });
        queued_ = false;
    }
}

void HostStream::tune(std::uint64_t nowUs) {
    const double bytesPerSecond = probing_ ? static_cast<double>(probing_->bitsPerSecond) / 8
                                           : static_cast<double>(pacedRate_) / 8 * paceOverRate;
    if (bytesPerSecond != pacerBytesPerSecond_) {
        pacerBytesPerSecond_ = bytesPerSecond;
        pacer_.changeRate(bytesPerSecond, nowUs);
    }
}

void HostStream::sendDue(std::uint64_t nowUs) {
    while (!waiting_.empty() && pacer_.take(sealedBytes(waiting_.front()), nowUs)) {
        send(PacketKind::Video, waiting_.front());
        waiting_.pop_front();
        ++videoSent_;
    }
}

std::uint32_t HostStream::pad(std::uint64_t nowUs) {
    std::uint32_t sent = 0;
    while (probing_ && waiting_.empty() &&
           pacer_.waitUs(reserve_ + probeDatagramBytes(setup_.way), nowUs) == 0 &&
           pacer_.take(probeDatagramBytes(setup_.way), nowUs)) {
        send(PacketKind::Probe, wire::write(wire::Probe{.burst = probing_->burst,
                                                        .index = probing_->sent + sent,
                                                        .sentUs = wire::nowMicros()},
                                            probeBytes(setup_.way)));
        ++sent;
    }
    return sent;
}

void HostStream::sendFrame(std::vector<std::string> payloads) {
    const std::optional<LinkPlan> planned = plan();
    const std::uint64_t nowUs = wire::nowMicros();
    const std::lock_guard lock{paceMutex_};
    if (planned && planned->bitsPerSecond != pacedRate_) {
        pacedRate_ = planned->bitsPerSecond;
        reserve_ =
            static_cast<std::size_t>(std::max(frameDatagramBytes(pacedRate_, setup_.way),
                                              static_cast<double>(probeDatagramBytes(setup_.way))));
        pacer_.set(pacerBytesPerSecond_, static_cast<double>(reserve_ + padRoom(setup_.way)));
        tune(nowUs);
    }
    const bool idle = waiting_.empty();
    const std::size_t frame = payloads.size();
    for (std::string& payload : payloads) {
        waiting_.push_back(std::move(payload));
    }
    sendDue(nowUs);
    paced_ += std::min(waiting_.size(), frame);
    if (idle && !waiting_.empty()) {
        queued_ = true;
        paceWake_.notify_one();
    }
}

void HostStream::send(PacketKind kind, std::string_view payload) {
    {
        const std::lock_guard lock{sendMutex_};
        if (!guest_) {
            return;
        }
        if (cap_.carriesAll()) {
            static_cast<void>(socket_.send(*guest_, seal_.seal(kind, payload)));
            return;
        }
        static_cast<void>(cap_.push(seal_.seal(kind, payload), wire::nowMicros()));
    }
    static_cast<void>(drainCap());
}

std::optional<std::uint64_t> HostStream::drainCap() {
    const std::lock_guard lock{sendMutex_};
    while (std::optional<LinkCap::Out> out = cap_.pop(wire::nowMicros())) {
        if (guest_) {
            static_cast<void>(socket_.send(*guest_, out->datagram));
        }
    }
    return cap_.nextUs();
}

void HostStream::end(std::string_view reason) {
    {
        const std::lock_guard lock{overMutex_};
        if (!joined_) {
            if (!ending_) {
                ending_ = reason;
            }
            return;
        }
    }
    const std::string payload = wire::write(wire::End{std::string{reason}});
    for (int i = 0; i < endRepeats; ++i) {
        send(PacketKind::End, payload);
    }
    finish(std::string{reason});
}

std::optional<std::string> HostStream::over() const {
    const std::lock_guard lock{overMutex_};
    return over_;
}

bool HostStream::ending() const {
    const std::lock_guard lock{overMutex_};
    return over_ || ending_;
}

void HostStream::finish(std::string reason) {
    const std::lock_guard lock{overMutex_};
    if (!over_) {
        lucent::info("stream", "remote play with {} is over: {}", setup_.guest, reason);
        over_ = std::move(reason);
    }
}

void HostStream::receive(const std::stop_token& stop) {
    std::vector<char> buffer(largestDatagram);
    const Clock::time_point started = Clock::now();
    Clock::time_point heard = started;
    Clock::time_point reached = started - reachEvery;
    while (!stop.stop_requested() && !over()) {
        if (!joined_ && setup_.guestAt && Clock::now() - reached >= reachEvery) {
            reached = Clock::now();
            reach(*setup_.guestAt);
        }
        UdpAddress from;
        const std::optional<std::size_t> got = socket_.receive(buffer, from, readWait);
        const Clock::time_point now = Clock::now();
        if (!got) {
            if (joined_ ? now - heard > quietLimit : now - started > joinLimit) {
                dropped_ = joined_.load();
                finish(joined_ ? "the guest stopped answering" : "the guest never came");
            }
            continue;
        }
        {
            const std::lock_guard lock{sendMutex_};
            if (setup_.way == LinkWay::Lan && guest_ && from != *guest_) {
                continue;
            }
        }
        const std::optional<Opened> opened = opener_.open({buffer.data(), *got});
        if (!opened) {
            continue;
        }
        if (!joined_) {
            join(from);
        } else if (setup_.way == LinkWay::Internet) {
            // A home router may move the guest to another port.
            const std::lock_guard lock{sendMutex_};
            guest_ = from;
        }
        heard = now;
        handle(*opened);
    }
}

void HostStream::reach(const UdpAddress& guest) {
    const std::lock_guard lock{sendMutex_};
    static_cast<void>(socket_.send(
        guest, seal_.seal(PacketKind::Ping, wire::write(wire::Ping{wire::nowMicros()}))));
}

void HostStream::join(const UdpAddress& from) {
    {
        const std::lock_guard lock{sendMutex_};
        guest_ = from;
    }
    lucent::info("stream", "{} joined remote play from UDP port {}", setup_.guest, from.port);
    std::optional<std::string> ending;
    {
        const std::lock_guard lock{overMutex_};
        joined_ = true;
        ending = ending_;
    }
    if (ending) {
        end(*ending);
    }
}

void HostStream::handle(const Opened& opened) {
    switch (opened.kind) {
    case PacketKind::Ping:
        if (const std::optional<wire::Ping> ping = wire::readPing(opened.payload)) {
            send(PacketKind::Pong, wire::write(wire::Pong{ping->sentUs, wire::nowMicros()}));
        }
        break;
    case PacketKind::Pad:
        if (const std::optional<wire::PadState> pad = wire::readPadState(opened.payload);
            pad && setup_.pad) {
            setup_.pad(*pad);
        }
        break;
    case PacketKind::PadMotion:
        if (const std::optional<wire::PadMotion> motion = wire::readPadMotion(opened.payload);
            motion && setup_.motion) {
            setup_.motion(*motion);
        }
        break;
    case PacketKind::Keys:
        if (const std::optional<wire::KeyState> keys = wire::readKeyState(opened.payload);
            keys && setup_.keyboard) {
            setup_.keyboard(*keys);
        }
        break;
    case PacketKind::Mouse:
        if (const std::optional<wire::MouseState> mouse = wire::readMouseState(opened.payload);
            mouse && setup_.mouse) {
            setup_.mouse(*mouse);
        }
        break;
    case PacketKind::End:
        if (const std::optional<wire::End> end = wire::readEnd(opened.payload)) {
            finish("the guest ended it: " + end->reason);
        }
        break;
    case PacketKind::Report:
        if (const std::optional<wire::Report> report = wire::readReport(opened.payload)) {
            bool noCodec = false;
            {
                const std::lock_guard lock{linkMutex_};
                link_.report(*report, wire::nowMicros());
                shownIn_ =
                    PictureSize{.width = report->pictureWidth, .height = report->pictureHeight};
                noCodec = link_.noCodec();
            }
            wantedRate_ = report->framesPerSecond;
            priority_ = report->priority;
            if (noCodec) {
                end("no video format both ends can use; its graphics driver may lack H.264 and "
                    "HEVC encoding");
            }
        }
        break;
    case PacketKind::KeyFrame:
        keyFrame_ = true;
        break;
    case PacketKind::Suspend:
        suspend_ = true;
        break;
    case PacketKind::LinkCap: {
        std::uint64_t bitsPerSecond = 0;
        const std::string_view text = opened.payload;
        if (std::from_chars(text.data(), text.data() + text.size(), bitsPerSecond).ec ==
            std::errc{}) {
            cap_.set(bitsPerSecond);
            lucent::info("stream",
                         "a test run caps what this host sends at {:.1f} Mbit/s (0 is none)",
                         static_cast<double>(bitsPerSecond) / 1e6);
        }
        break;
    }
    case PacketKind::Mapping:
        if (const std::optional<wire::PadMapping> mapping = wire::readPadMapping(opened.payload);
            !mapping) {
            lucent::warn("stream", "the guest's mapping of {} bytes cannot be read",
                         opened.payload.size());
        } else if (setup_.mapping) {
            setup_.mapping(*mapping);
        }
        break;
    case PacketKind::Pong:
    case PacketKind::Video:
    case PacketKind::Audio:
    case PacketKind::Probe:
    case PacketKind::Netplay:
    case PacketKind::Stage:
    case PacketKind::Panel:
    case PacketKind::Shape:
    case PacketKind::Pointer:
    case PacketKind::Rumble:
        break;
    }
}

} // namespace opensu::stream
