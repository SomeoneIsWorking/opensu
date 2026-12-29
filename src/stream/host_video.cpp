#include "host_video.hpp"

#include "frame_parity.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "guest_fit.hpp"
#include "lucent/log.h"
#include "stream_wire.hpp"

namespace opensu::stream {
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

/// The fewest bits a pixel HEVC's frames get at every frame before a smaller picture, upscaled on
/// the guest, looks better; H.264 needs half again. A larger picture needs this much more.
constexpr double leastBitsPerPixel = 0.04;
constexpr double h264LeastBitsPerPixel = 0.06;
constexpr double raiseMargin = 1.25;

/// A codec's least bits a pixel.
double leastFor(VideoCodec codec) {
    return codec == VideoCodec::H264 ? h264LeastBitsPerPixel : leastBitsPerPixel;
}

/// What a hardware codec's picture is sized for: the plan's bits a second, counted at
/// `framesPerSecond` (every frame but under Quality, so a frame rate the guest asked for to keep up
/// moves it not), each pixel owed `margin` times its least bits.
struct RateBudget {
    std::uint64_t bitsPerSecond{0};
    double framesPerSecond{videoFramesPerSecond};
    double margin{1.0};
};

/// The step of `pictureScaleSteps` a hardware codec's `size` is coded at, from `current`: down
/// while it gets less than its least bits a pixel under `budget`, up while the larger one gets
/// that with `raiseMargin` to spare.
std::size_t rateStep(PictureSize size, VideoCodec codec, RateBudget budget, std::size_t current) {
    const double least = leastFor(codec) * budget.margin;
    const double coded = static_cast<double>(budget.bitsPerSecond) / (1 + parityShare);
    const double pixels = static_cast<double>(size.width) * size.height * budget.framesPerSecond;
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
/// codec's, and no more than its pixels can use. The encoder spreads it over every frame
/// captured, so a frame sent at fewer a second keeps its share and the link carries less; under
/// Quality each of `framesPerSecond` (0 for every one) gets the whole rate instead.
std::uint64_t codedBits(const StageFrame& frame, VideoCodec codec, std::uint64_t bitsPerSecond,
                        StreamPriority priority, std::uint8_t framesPerSecond) {
    const bool pyroWave = codec == VideoCodec::PyroWave;
    const double pixelsPerSecond =
        static_cast<double>(frame.picture.width) * frame.picture.height * videoFramesPerSecond;
    const double most = pixelsPerSecond * (pyroWave ? pyroWaveMostBitsPerPixel : mostBitsPerPixel);
    const double planned = pyroWave ? static_cast<double>(bitsPerSecond)
                                    : static_cast<double>(bitsPerSecond) / (1 + parityShare);
    const double spread = priority == StreamPriority::Quality && !pyroWave &&
                                  framesPerSecond != 0 && framesPerSecond < videoFramesPerSecond
                              ? static_cast<double>(videoFramesPerSecond) / framesPerSecond
                              : 1.0;
    return static_cast<std::uint64_t>(std::min(planned, most) * spread);
}

} // namespace

HostVideo::HostVideo(Audience& audience, StageCapture& stage)
    : audience_{audience},
      capture_{stage.subscribe(StageCapture::Subscriber{
          .coded =
              [this](gpu2d::ImportedYcbcr picture, std::uint64_t capturedUs) {
                  take(StageFrame{.picture = std::move(picture), .capturedUs = capturedUs});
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
    StageFrame frame = std::move(*heldBack_);
    heldBack_.reset();
    frame.capturedUs = wire::nowMicros();
    send(frame);
}

void HostVideo::take(const StageFrame& frame) {
    const std::lock_guard lock{sendMutex_};
    if (!held_) {
        heldBack_.reset();
        send(frame);
        return;
    }
    heldBack_ = frame;
}

PictureSize HostVideo::worthCoding(PictureSize picture, PictureSize game) noexcept {
    if (game.width <= 0 || game.height <= 0) {
        return picture;
    }
    const double shownAt = std::min(static_cast<double>(picture.width) / game.width,
                                    static_cast<double>(picture.height) / game.height);
    if (shownAt <= 1.0) {
        return picture;
    }
    return PictureSize{.width = static_cast<int>(std::lround(picture.width / shownAt)),
                       .height = static_cast<int>(std::lround(picture.height / shownAt))};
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
            wanted = worthCoding(wanted, game_);
            if (plan->codec != VideoCodec::PyroWave &&
                stream->priority() == StreamPriority::Quality) {
                // Frames go before the picture: the fewest that give it all its bits, and only at
                // the fewest does it shrink.
                const std::uint8_t rate =
                    qualityRate(static_cast<double>(plan->bitsPerSecond) / (1 + parityShare),
                                static_cast<double>(wanted.width) * wanted.height,
                                leastFor(plan->codec), videoFramesPerSecond);
                qualityRate_ = rate;
                rateStep_ = rateStep(wanted, plan->codec,
                                     RateBudget{.bitsPerSecond = plan->bitsPerSecond,
                                                .framesPerSecond = static_cast<double>(
                                                    rate == 0 ? videoFramesPerSecond : rate),
                                                .margin = qualityBitsMargin},
                                     rateStep_);
                const double scale = pictureScaleSteps.at(rateStep_);
                wanted = PictureSize{.width = static_cast<int>(wanted.width * scale),
                                     .height = static_cast<int>(wanted.height * scale)};
            } else if (plan->codec != VideoCodec::PyroWave) {
                rateStep_ = rateStep(wanted, plan->codec,
                                     RateBudget{.bitsPerSecond = plan->bitsPerSecond}, rateStep_);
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

void HostVideo::send(const StageFrame& frame) {
    audience_.visit([this, &frame](std::span<HostStream* const> streams) {
        std::map<VideoCodec, Group> groups;
        for (HostStream* stream : streams) {
            if (const std::optional<LinkPlan> plan = stream->plan()) {
                Group& group = groups[plan->codec];
                const StreamPriority priority = stream->priority();
                std::uint8_t wanted = stream->wantedRate();
                if (priority == StreamPriority::Quality && plan->codec != VideoCodec::PyroWave) {
                    wanted = slowerRate(wanted, qualityRate_.load());
                }
                if (group.guests.empty()) {
                    group.bitsPerSecond = plan->bitsPerSecond;
                    group.framesPerSecond = wanted;
                    group.priority = priority;
                    group.way = stream->way();
                } else {
                    group.bitsPerSecond = std::min(group.bitsPerSecond, plan->bitsPerSecond);
                    group.framesPerSecond = group.framesPerSecond == 0 || wanted == 0
                                                ? 0
                                                : std::max(group.framesPerSecond, wanted);
                    // One encode for guests of different minds codes as Balanced.
                    if (group.priority != priority) {
                        group.priority = StreamPriority::Balanced;
                    }
                    // Packets that pass the narrower way pass the other.
                    if (stream->way() == LinkWay::Internet) {
                        group.way = LinkWay::Internet;
                    }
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
        std::optional<gpu2d::ImportedYcbcr> kept = keepStagePicture(frame.picture);
        const std::lock_guard lock{lastMutex_};
        lastNumber_ = number;
        last_ = std::move(kept);
    });
}

bool HostVideo::due(const StageFrame& frame, VideoCodec codec, const Group& group) const {
    const auto found = encodings_.find(codec);
    return found == encodings_.end() ||
           found->second.pace.due(frame.capturedUs, group.framesPerSecond, videoFramesPerSecond);
}

bool HostVideo::code(const StageFrame& frame, VideoCodec codec, const Group& group,
                     std::uint32_t number) {
    bool key = false;
    for (HostStream* stream : group.guests) {
        key = stream->takeKeyFrame() || key;
    }
    Encoding& encoding = encodings_[codec];
    if (!encoding.encoder) {
        try {
            encoding.encoder = openEncoder(codec);
            if (!encoding.encoder->takesPictures()) {
                throw std::runtime_error{"it reads planes, and the stage's frames stay on the GPU"};
            }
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
    encoding.encoder->packetsFor(group.way);
    try {
        coded = encoding.encoder->encodePicture(
            frame.picture,
            codedBits(frame, codec, group.bitsPerSecond, group.priority, group.framesPerSecond),
            key);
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
                             .width = static_cast<std::uint16_t>(codedSide(frame.picture.width)),
                             .height = static_cast<std::uint16_t>(codedSide(frame.picture.height)),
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
    if (lastNumber_ == 0 || !last_) {
        return std::nullopt;
    }
    Picture picture{.width = codedSide(last_->width),
                    .height = codedSide(last_->height),
                    .rgba = {},
                    .imported = std::nullopt,
                    .generated = std::nullopt,
                    .frame = std::nullopt};
    const bool read = readStagePicture(*last_, [&picture](const CapturedFrame& frame) {
        rgbaFromYcbcr(YcbcrPlanes{.luma = frame.luma,
                                  .blue = frame.chroma,
                                  .red = frame.chroma.subspan(1),
                                  .width = picture.width,
                                  .height = picture.height,
                                  .lumaStride = frame.stride,
                                  .chromaStride = frame.stride,
                                  .chromaStep = 2},
                      picture.rgba);
    });
    if (!read) {
        return std::nullopt;
    }
    return std::pair{lastNumber_, std::move(picture)};
}

} // namespace opensu::stream
