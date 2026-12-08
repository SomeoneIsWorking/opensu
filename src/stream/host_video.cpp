#include "host_video.hpp"

#include "frame_parity.hpp"

#include <algorithm>
#include <initializer_list>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "guest_fit.hpp"
#include "lucent/log.h"
#include "stream_wire.hpp"

namespace paintedwall::stream {
namespace {

/// The longest side a hardware codec is sent; the guest scales up from there.
constexpr int hardwareSide = 1920;

PictureSize within(PictureSize size, int side) {
    const int longest = std::max(size.width, size.height);
    if (longest <= side) {
        return size;
    }
    return PictureSize{.width = size.width * side / longest,
                       .height = size.height * side / longest};
}

/// `size` scaled down, its shape kept, until it fits within `box`; as it is when it does.
PictureSize inside(PictureSize size, PictureSize box) {
    if (size.width <= box.width && size.height <= box.height) {
        return size;
    }
    const double scale = std::min(static_cast<double>(box.width) / size.width,
                                  static_cast<double>(box.height) / size.height);
    return PictureSize{.width = static_cast<int>(size.width * scale),
                       .height = static_cast<int>(size.height * scale)};
}

/// The fewest bits a pixel HEVC's frames get at every frame before a smaller picture, upscaled on
/// the guest, looks better; H.264 needs half again. A larger picture needs this much more.
constexpr double leastBitsPerPixel = 0.04;
constexpr double h264LeastBitsPerPixel = 0.06;
constexpr double raiseMargin = 1.25;

/// The step of `pictureScaleSteps` a hardware codec's `size` is coded at, from `current`: down
/// while it gets less than its least bits a pixel at `bitsPerSecond`, up while the larger one gets
/// that with `raiseMargin` to spare. Counted at every frame, so an asked frame rate moves it not.
std::size_t rateStep(PictureSize size, VideoCodec codec, std::uint64_t bitsPerSecond,
                     std::size_t current) {
    const double least = codec == VideoCodec::H264 ? h264LeastBitsPerPixel : leastBitsPerPixel;
    const double coded = static_cast<double>(bitsPerSecond) / (1 + parityShare);
    const double pixels = static_cast<double>(size.width) * size.height * videoFramesPerSecond;
    const auto bits = [coded, pixels](std::size_t step) {
        const double scale = pictureScaleSteps.at(step);
        return coded / (pixels * scale * scale);
    };
    std::size_t step = current;
    while (step + 1 < pictureScaleSteps.size() && bits(step) < least) {
        ++step;
    }
    while (step > 0 && bits(step - 1) >= least * raiseMargin) {
        --step;
    }
    return step;
}

/// All a hardware codec's picture can use: at a constant rate it pads a small one up to the plan.
constexpr double mostBitsPerPixel = 2;
/// The most a PyroWave picture is coded at, so a smaller picture is also fewer bytes on the wire.
constexpr double pyroWaveMostBitsPerPixel = 1.5;

/// The rate an encoder codes `frame` at: the plan's, less the parity sent beside a hardware
/// codec's, and no more than its pixels can use.
std::uint64_t codedBits(const CapturedFrame& frame, VideoCodec codec, std::uint64_t bitsPerSecond) {
    const bool pyroWave = codec == VideoCodec::PyroWave;
    const double pixelsPerSecond =
        static_cast<double>(frame.width) * frame.height * videoFramesPerSecond;
    const double most = pixelsPerSecond * (pyroWave ? pyroWaveMostBitsPerPixel : mostBitsPerPixel);
    const double planned = pyroWave ? static_cast<double>(bitsPerSecond)
                                    : static_cast<double>(bitsPerSecond) / (1 + parityShare);
    return static_cast<std::uint64_t>(std::min(planned, most));
}

} // namespace

HostVideo::HostVideo(Audience& audience, StageCapture& stage)
    : audience_{audience},
      capture_{stage.subscribe(StageCapture::Subscriber{.frame =
                                                            [this](const CapturedFrame& frame) {
                                                                take(frame);
                                                            },
                                                        .picture = {}})} {
}

void HostVideo::hold(bool held) {
    if (held_.exchange(held) == held || held) {
        return;
    }
    const std::lock_guard lock{sendMutex_};
    if (!heldBack_) {
        return;
    }
    CapturedFrame frame = *heldBack_;
    heldBack_.reset();
    frame.capturedUs = wire::nowMicros();
    send(frame);
}

void HostVideo::take(const CapturedFrame& frame) {
    const std::lock_guard lock{sendMutex_};
    if (!held_) {
        heldBack_.reset();
        send(frame);
        return;
    }
    heldPlanes_.assign(frame.luma.begin(), frame.luma.end());
    heldPlanes_.insert(heldPlanes_.end(), frame.chroma.begin(), frame.chroma.end());
    const std::span<const std::uint8_t> planes{heldPlanes_};
    heldBack_ = CapturedFrame{.width = frame.width,
                              .height = frame.height,
                              .stride = frame.stride,
                              .luma = planes.first(frame.luma.size()),
                              .chroma = planes.subspan(frame.luma.size()),
                              .capturedUs = frame.capturedUs};
}

void HostVideo::fit() {
    if (native_.width > 0) {
        capture_.fit(native_);
        return;
    }
    PictureSize largest;
    audience_.visit([this, &largest](std::span<HostStream* const> streams) {
        for (const HostStream* stream : streams) {
            const std::optional<LinkPlan> plan = stream->plan();
            if (!plan) {
                continue;
            }
            // Until the guest says, the game's window, which remote play gave the guest's shape.
            const PictureSize said = stream->shownIn();
            const PictureSize shown = said.width > 0 && said.height > 0 ? said : game_;
            PictureSize wanted =
                plan->codec == VideoCodec::PyroWave ? shown : within(shown, hardwareSide);
            if (game_.width > 0 && game_.height > 0) {
                wanted = inside(wanted, game_);
            }
            if (plan->codec != VideoCodec::PyroWave) {
                rateStep_ = rateStep(wanted, plan->codec, plan->bitsPerSecond, rateStep_);
                const double scale = pictureScaleSteps.at(rateStep_);
                wanted = PictureSize{.width = static_cast<int>(wanted.width * scale),
                                     .height = static_cast<int>(wanted.height * scale)};
            }
            largest.width = std::max(largest.width, wanted.width);
            largest.height = std::max(largest.height, wanted.height);
        }
    });
    // The guests' shape, so a game that does not fill the host's screen fills theirs.
    if (largest.width > 0 && largest.height > 0) {
        capture_.fit(largest);
    }
}

void HostVideo::send(const CapturedFrame& frame) {
    audience_.visit([this, &frame](std::span<HostStream* const> streams) {
        std::map<VideoCodec, Group> groups;
        for (HostStream* stream : streams) {
            if (const std::optional<LinkPlan> plan = stream->plan()) {
                Group& group = groups[plan->codec];
                const std::uint8_t wanted = stream->wantedRate();
                if (group.guests.empty()) {
                    group.bitsPerSecond = plan->bitsPerSecond;
                    group.framesPerSecond = wanted;
                } else {
                    group.bitsPerSecond = std::min(group.bitsPerSecond, plan->bitsPerSecond);
                    group.framesPerSecond = group.framesPerSecond == 0 || wanted == 0
                                                ? 0
                                                : std::max(group.framesPerSecond, wanted);
                }
                group.guests.push_back(stream);
            }
        }
        std::erase_if(encodings_, [&groups](const auto& encoding) {
            return !groups.contains(encoding.first);
        });
        if (groups.empty()) {
            return;
        }
        const std::uint32_t number = frames_ + 1;
        bool sent = false;
        for (const auto& [codec, group] : groups) {
            if (due(frame, codec, group)) {
                sent = code(frame, codec, group, number) || sent;
            }
        }
        if (!sent) {
            return;
        }
        frames_ = number;
        const std::lock_guard lock{lastMutex_};
        lastNumber_ = number;
        lastWidth_ = codedSide(frame.width);
        lastHeight_ = codedSide(frame.height);
        lastStride_ = frame.stride;
        last_.assign(frame.luma.begin(), frame.luma.end());
        last_.insert(last_.end(), frame.chroma.begin(), frame.chroma.end());
    });
}

bool HostVideo::due(const CapturedFrame& frame, VideoCodec codec, const Group& group) const {
    const auto found = encodings_.find(codec);
    return found == encodings_.end() ||
           found->second.pace.due(frame.capturedUs, group.framesPerSecond, videoFramesPerSecond);
}

bool HostVideo::code(const CapturedFrame& frame, VideoCodec codec, const Group& group,
                     std::uint32_t number) {
    bool key = false;
    for (HostStream* stream : group.guests) {
        key = stream->takeKeyFrame() || key;
    }
    Encoding& encoding = encodings_[codec];
    if (!encoding.encoder) {
        try {
            encoding.encoder = openEncoder(codec);
        } catch (const std::runtime_error& failure) {
            lucent::warn("video", "cannot code with {}: {}", nameOf(codec), failure.what());
            encodings_.erase(codec);
            for (HostStream* stream : group.guests) {
                stream->refuse(codec);
            }
            return false;
        }
        key = true;
    }
    const std::vector<const HostStream*> guests{group.guests.begin(), group.guests.end()};
    if (guests != encoding.guests || group.bitsPerSecond != encoding.bitsPerSecond) {
        // A guest new to this codec starts on a key frame.
        key = key || std::ranges::any_of(guests, [&encoding](const HostStream* stream) {
                  return std::ranges::find(encoding.guests, stream) == encoding.guests.end();
              });
        if (guests != encoding.guests) {
            lucent::info("video", "coding {} at {:.1f} Mbit/s for {} guest{}", nameOf(codec),
                         static_cast<double>(group.bitsPerSecond) / 1e6, guests.size(),
                         guests.size() == 1 ? "" : "s");
        }
        encoding.guests = guests;
        encoding.bitsPerSecond = group.bitsPerSecond;
    }
    CodedFrame coded;
    try {
        coded = encoding.encoder->encode(frame, codedBits(frame, codec, group.bitsPerSecond), key);
    } catch (const std::runtime_error& failure) {
        encodings_.erase(codec);
        for (HostStream* stream : group.guests) {
            stream->end(failure.what());
        }
        return false;
    }
    if (coded.packets.empty()) {
        return false;
    }
    const std::uint64_t encodedUs = wire::nowMicros();
    std::vector<std::string> parity;
    if (codec != VideoCodec::PyroWave) {
        parity = parityOf(coded.packets);
    }
    wire::VideoPacket packet{.frame = number,
                             .width = static_cast<std::uint16_t>(codedSide(frame.width)),
                             .height = static_cast<std::uint16_t>(codedSide(frame.height)),
                             .codec = static_cast<std::uint8_t>(codec),
                             .key = coded.key,
                             .part = 0,
                             .parts = static_cast<std::uint16_t>(coded.packets.size()),
                             .parity = static_cast<std::uint16_t>(parity.size()),
                             .lastBytes = static_cast<std::uint16_t>(coded.packets.back().size()),
                             .capturedUs = frame.capturedUs,
                             .encodedUs = encodedUs,
                             .sentUs = wire::nowMicros(),
                             .data = {}};
    std::vector<std::string> payloads;
    payloads.reserve(coded.packets.size() + parity.size());
    for (std::vector<std::string>* packets : {&coded.packets, &parity}) {
        for (std::string& data : *packets) {
            packet.data = std::move(data);
            payloads.push_back(wire::write(packet));
            ++packet.part;
        }
    }
    for (std::size_t i = 0; i + 1 < group.guests.size(); ++i) {
        group.guests[i]->sendFrame(payloads);
    }
    group.guests.back()->sendFrame(std::move(payloads));
    encoding.pace.sent(frame.capturedUs, group.framesPerSecond);
    return true;
}

std::optional<std::pair<std::uint32_t, Picture>> HostVideo::lastSent() const {
    const std::lock_guard lock{lastMutex_};
    if (lastNumber_ == 0) {
        return std::nullopt;
    }
    const std::span<const std::uint8_t> planes{last_};
    const std::size_t chromaAt = lastStride_ * static_cast<std::size_t>(lastHeight_);
    Picture picture{.width = lastWidth_,
                    .height = lastHeight_,
                    .rgba = {},
                    .dmabuf = std::nullopt,
                    .generated = std::nullopt,
                    .frame = std::nullopt};
    rgbaFromYcbcr(YcbcrPlanes{.luma = planes.subspan(0, chromaAt),
                              .blue = planes.subspan(chromaAt),
                              .red = planes.subspan(chromaAt + 1),
                              .width = lastWidth_,
                              .height = lastHeight_,
                              .lumaStride = lastStride_,
                              .chromaStride = lastStride_,
                              .chromaStep = 2},
                  picture.rgba);
    return std::pair{lastNumber_, std::move(picture)};
}

} // namespace paintedwall::stream
