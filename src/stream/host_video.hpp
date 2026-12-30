// host_video — the host's pictures for one session: each frame its Gamescope composes, coded as it
// arrives and sent to every guest of the audience a packet per datagram, every packet carrying when
// the frame was captured, coded and sent. Each guest's link plans its codec and rate
// (`HostStream::plan`); the guests planned onto one codec share one encode of it at the lowest of
// their rates, so a slow guest on a hardware codec does not take PyroWave from the others. A frame
// is numbered once, the same in every encode. Frames before a guest joined and its link was probed
// are not sent to it. A codec that cannot open or fails is refused to its guests' links, which plan
// another; a key frame goes out when a codec's guests change or one of them asks. A guest may ask
// for fewer frames a second (`HostStream::wantedRate`); a codec's guests get the most any of them
// asks, every frame for one that asks for all, and each frame keeps its byte budget, so 30 halves
// the bit rate and the encode work. The newest frame is kept, so the control channel can show what
// went out; the newest frame captured while held is sent when the hold ends. A frame never leaves
// the GPU: a hardware codec codes Gamescope's buffer where it lies (`VideoEncoder::encodePicture`),
// so PyroWave, which reads planes, is not hosted.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

#include "audience.hpp"
#include "frame_pace.hpp"
#include "host_stream.hpp"
#include "stage_capture.hpp"
#include "stream_priority.hpp"
#include "video_codec.hpp"

namespace opensu::stream {

class HostVideo {
  public:
    /// Sends what `stage` shows to `audience`; both outlive this. Throws `std::runtime_error` when
    /// the stage cannot be captured.
    HostVideo(Audience& audience, StageCapture& stage);
    ~HostVideo() = default;
    HostVideo(const HostVideo&) = delete;
    HostVideo& operator=(const HostVideo&) = delete;
    HostVideo(HostVideo&&) = delete;
    HostVideo& operator=(HostVideo&&) = delete;

    /// Frames of exactly `size` from now on, whatever the guests show them in. Main loop only.
    void native(PictureSize size) noexcept {
        native_ = size;
    }

    /// The game window's own size, 0 by 0 for unknown: no picture is coded larger, since one
    /// would only carry Gamescope's upscale of it. Main loop only.
    void game(PictureSize size) noexcept {
        game_ = size;
    }

    /// While `held`, nothing is sent: the Gamescope still shows the shell, not the game. The
    /// newest frame held back is sent when the hold ends, since Gamescope sends a window again only
    /// when it draws again. Any thread.
    void hold(bool held);

    /// `picture`, its shape kept, no larger than shows every pixel of a `game` window inside it,
    /// bars included; as it is when the game is shrunk in it or its size is unknown (0 by 0).
    [[nodiscard]] static PictureSize worthCoding(PictureSize picture, PictureSize game) noexcept;

    /// Fits the capture to the largest picture its guests show, and a hardware codec's guest to
    /// what it codes smoothly at their rates. Throws `std::runtime_error` when the capture cannot
    /// follow. The loop's thread.
    void fit();

    /// The newest frame sent and its number; nothing before the first.
    [[nodiscard]] std::optional<std::pair<std::uint32_t, Picture>> lastSent() const;

  private:
    /// One codec's encoder, the streams it coded for last and at what rate, and the capture time
    /// of the last frame it sent.
    struct Encoding {
        std::unique_ptr<VideoEncoder> encoder;
        std::vector<const HostStream*> guests;
        std::uint64_t bitsPerSecond{0};
        FramePace pace;
    };
    /// The guests planned onto one codec, the lowest of their rates and the most frames a second
    /// any of them wants (0 for every frame).
    struct Group {
        std::vector<HostStream*> guests;
        std::uint64_t bitsPerSecond{0};
        std::uint8_t framesPerSecond{0};
        StreamPriority priority{StreamPriority::Balanced};
        LinkWay way{LinkWay::Lan};
    };

    /// A frame as it arrives: kept while held, else sent.
    void take(const StageFrame& frame);
    /// Under `sendMutex_`.
    void send(const StageFrame& frame);
    /// Whether `frame` is due for `codec`'s `group` at the rate it wants.
    [[nodiscard]] bool due(const StageFrame& frame, VideoCodec codec, const Group& group) const;
    /// `codec` failed for `group`: its encoder goes, and the guests' links plan another codec.
    void giveUp(VideoCodec codec, const Group& group, const char* why);
    /// Codes `frame` as `number` for `group` with `codec` and sends it to each of them; false when
    /// nothing went.
    bool code(const StageFrame& frame, VideoCodec codec, const Group& group, std::uint32_t number);

    Audience& audience_;
    std::atomic<bool> held_{false};
    PictureSize native_;
    PictureSize game_;
    /// The step of `pictureScaleSteps` a hardware codec's picture is coded at for its rate.
    std::size_t rateStep_{0};
    /// The frames a second a Quality guest's hardware codec is sent at its rate (`qualityRate`),
    /// 0 for every one; set by `fit`, read by the capture thread.
    std::atomic<std::uint8_t> qualityRate_{0};
    /// Sending, from the capture thread or from the hold's end.
    std::mutex sendMutex_;
    /// The newest frame captured while held, Gamescope's buffer kept for it; under `sendMutex_`.
    std::optional<StageFrame> heldBack_;
    /// Under `sendMutex_`.
    std::map<VideoCodec, Encoding> encodings_;
    std::uint32_t frames_{0};
    /// The newest frame sent, on descriptors of its own (`keepStagePicture`): Gamescope may have
    /// drawn a later frame into it by the time it is looked at.
    mutable std::mutex lastMutex_;
    std::uint32_t lastNumber_{0};
    std::optional<gpu2d::ImportedYcbcr> last_;
    /// Last, so it stops before what it uses goes.
    StageCapture::Subscription capture_;
};

} // namespace opensu::stream
