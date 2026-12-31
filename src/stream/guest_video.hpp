// guest_video — the guest's pictures for one session: the host's packets queued as they come and
// fed to the decoder of their codec on a thread of its own, so a slow decode never holds up the
// stream's receiving; each frame is decoded once all of its packets are in and handed to the loop,
// or to a thread waiting for it, newest first. A frame still missing packets when the next one
// starts is dropped; for a codec whose frames build on each other the guest then wants a key frame,
// and on PyroWave a whole frame the decoder reaches only after two newer ones began arriving is
// skipped (late). Each shown frame's way from the host's capture to this screen is timed by stage,
// on this clock
// (`hostAheadUs` moves the host's times over). A hardware codec's pictures stay in the decoder's
// own memory while the screen can sample them, and are read back once it says it cannot.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "capture_rate.hpp"
#include "guest_fit.hpp"
#include "playout_delay.hpp"
#include "stream_meter.hpp"
#include "stream_wire.hpp"
#include "video_codec.hpp"

namespace opensu::stream {

/// How long a stream goes without a picture before the guest warns that it shows none.
inline constexpr std::chrono::seconds silenceWarned{5};
/// The decoded frames a guest holds for its loop, enough for the longest stall it waits out.
inline constexpr std::size_t framesHeldMost = 12;

class GuestVideo {
  public:
    /// Starts the decoding thread, its pictures left in `memory`; `came` is called on it after
    /// each decoded frame. A codec's decoder opens with its first packet.
    GuestVideo(PictureMemory memory, std::function<void()> came);
    ~GuestVideo() = default;
    GuestVideo(const GuestVideo&) = delete;
    GuestVideo& operator=(const GuestVideo&) = delete;
    GuestVideo(GuestVideo&&) = delete;
    GuestVideo& operator=(GuestVideo&&) = delete;

    /// Queues one packet of the host's, which came at `receivedUs` while the host's clock was
    /// `hostAheadUs` ahead of this one; whether a key frame is wanted (asked until one decodes).
    /// On the stream's thread.
    bool take(const wire::VideoPacket& packet, std::uint64_t receivedUs, std::int64_t hostAheadUs);

    /// A decoded frame not taken yet, with when the host captured and sent it and when it was
    /// decoded, on this clock. Any thread.
    struct Frame {
        std::uint32_t number{0};
        Picture picture;
        std::uint64_t capturedUs{0};
        std::uint64_t sentUs{0};
        std::uint64_t decodedUs{0};
    };
    /// When `takeFrame` has a frame, on a display refreshing every `refreshUs`: `nowUs` or
    /// earlier for now, nothing until another is decoded. Any thread.
    [[nodiscard]] std::optional<std::uint64_t> dueUs(std::uint64_t nowUs, std::uint64_t refreshUs);
    /// The frame to show at `nowUs`: the newest sent at least the playout delay ago
    /// (`PlayoutDelay`), so a burst after a link's stall plays out a frame a refresh; frames before
    /// it are let go; with `framesHeldMost` held and none due, the oldest. Any thread.
    [[nodiscard]] std::optional<Frame> takeFrame(std::uint64_t nowUs);
    /// The newest decoded frame, waiting for one to be decoded; nothing once `stop` is asked.
    /// Frame generation paces its own, so it never waits out a stall. Any thread.
    [[nodiscard]] std::optional<Frame> waitFrame(const std::stop_token& stop);
    /// The frame showing frame `number` was submitted at `submittedUs`, into the window when
    /// `drawn` (a hidden window has no surface). Any thread.
    void presented(std::uint32_t number, std::uint64_t submittedUs, bool drawn);
    /// The loop presented into the window, a new frame in it or not, with when it began asking
    /// for the image, had it and submitted; traced on the `videotrace` channel. Any thread.
    void passed(std::uint64_t beganUs, std::uint64_t acquiredUs, std::uint64_t submittedUs);
    /// The newest frame decoded, taken or not, and its number; nothing before the first.
    [[nodiscard]] std::optional<Frame> lastDecoded() const;
    /// Decodes into `memory` from the next frame on: CPU memory for a screen that could not sample
    /// a picture in the GPU's or a generator that takes CPU RGBA. Any thread.
    void setMemory(PictureMemory memory);

    /// How the frames went: counts, and the 50th and 95th percentile of each stage in
    /// milliseconds, as one line for the control channel.
    [[nodiscard]] std::string summary() const;
    /// The frames shown and lost or skipped late so far, and the latency of those shown last, for
    /// the stream's meter (`StreamCounts`; the link's fields left 0). Any thread.
    [[nodiscard]] StreamCounts counts() const;
    /// This guest lost or skipped too many PyroWave frames to keep it (`GuestFit`). Any thread.
    [[nodiscard]] bool pyroWaveGivenUp() const noexcept {
        return pyroWaveGivenUp_.load();
    }
    /// The share of its screen's size this guest decodes PyroWave in on time (`GuestFit`). Any
    /// thread.
    [[nodiscard]] double scaleFit() const noexcept {
        return scaleFit_.load();
    }
    /// The frames a second decoded frames arrive at (`CaptureRate`). Any thread.
    [[nodiscard]] double framesPerSecond() const noexcept {
        return framesPerSecond_.load();
    }
    /// The frames a second this guest keeps up with, 0 for all (`GuestFit`). Any thread.
    [[nodiscard]] std::uint8_t framesPerSecondFit() const noexcept {
        return framesPerSecondFit_.load();
    }
    /// Whether that is for a link that does not carry more, not for a stall (`GuestFit::slowed`).
    /// Any thread.
    [[nodiscard]] bool slowed() const noexcept {
        return slowed_.load();
    }
    /// What the stream gives up first, which the fit follows from its next window. Any thread.
    void prefer(StreamPriority priority) noexcept {
        priority_ = priority;
    }

  private:
    /// A frame's times on this clock, from the host's capture to the screen.
    struct Times {
        std::uint32_t number{0};
        double capturedUs{0};
        double encodedUs{0};
        double sentUs{0};
        double receivedUs{0};
        double decodedUs{0};
        /// When the loop took it to show; 0 before.
        double takenUs{0};
    };
    /// One shown frame's stages, in milliseconds.
    struct Stages {
        double encode{0};
        double send{0};
        double network{0};
        double decode{0};
        /// Decoded to submitted, split at the loop taking it: `wait` before, `show` after.
        double submit{0};
        double wait{0};
        double show{0};
        double total{0};
    };

    struct Queued {
        wire::VideoPacket packet;
        std::uint64_t receivedUs{0};
        std::int64_t hostAheadUs{0};
    };
    void decodeLoop(const std::stop_token& stop);
    /// Warns once a stretch with no picture lasts `silenceWarned`. Decoding thread.
    void noteSilence();
    /// Judges how the guest keeps up (`GuestFit`). Decoding thread.
    void noteFit();
    /// One packet into the decoder, and a frame out if one is ready. Decoding thread.
    void decode(const Queued& queued);
    /// `picture`, of the frame numbered in it or else `number`, as the newest decoded.
    void finish(VideoCodec codec, Picture picture, std::uint32_t number);
    /// Whether a decoder holds frames that have not come out, and any it has ready.
    [[nodiscard]] bool behind() const;
    void collect();

    /// Each codec's decoder once its first packet came, and the codec of the frame shown last;
    /// on the decoding thread.
    std::map<VideoCodec, std::unique_ptr<VideoDecoder>> decoders_;
    /// Codecs whose decoder failed to open; their packets are dropped, not tried again.
    VideoCodecs undecodable_{0};
    /// The frame whose packets are going into the decoder, on the decoding thread.
    std::optional<Times> building_;
    /// The newest frame handed to its decoder; later packets of it are its parity.
    std::uint32_t handedOn_{0};
    /// Whole frames given to a decoder whose pictures have not come out, oldest first.
    std::deque<Times> inFlight_;
    /// The decoder last given a packet waits for a key frame.
    std::atomic<bool> keyWanted_{false};
    std::atomic<PictureMemory> memory_;
    std::function<void()> came_;
    /// When the last picture came out, or the stream began; packets since; on the decoding thread.
    std::chrono::steady_clock::time_point lastPictureAt_;
    std::size_t packetsSincePicture_{0};
    /// Key frames begun and frames the decoder took since the last picture.
    std::size_t keysSincePicture_{0};
    std::size_t wholeSincePicture_{0};
    /// The current stretch without a picture was warned about.
    bool silent_{false};
    GuestFit fit_;
    std::atomic<bool> pyroWaveGivenUp_{false};
    std::atomic<std::uint8_t> framesPerSecondFit_{0};
    std::atomic<bool> slowed_{false};
    std::atomic<StreamPriority> priority_{StreamPriority::Balanced};
    std::atomic<double> scaleFit_{1.0};
    /// The decoded frames' rate, on the decoding thread.
    CaptureRate captureRate_;
    std::atomic<double> framesPerSecond_{0.0};
    /// Why the last fit verdict changed what this guest asks for; under `mutex_`.
    std::string fitWhy_;

    std::mutex queueMutex_;
    std::condition_variable_any queued_;
    std::vector<Queued> queue_;

    mutable std::mutex mutex_;
    /// Notified when `fresh_` gets a frame.
    std::condition_variable_any decodedOne_;
    /// Decoded frames not taken, oldest first.
    std::deque<Frame> fresh_;
    PlayoutDelay playout_;
    /// Hands over `fresh_`'s frame at `index`, letting the older go, and notes when. Under
    /// `mutex_`.
    std::optional<Frame> handOver(std::size_t index, double nowUs);
    /// Lets the oldest fresh frame go untaken at `atUs`. Under `mutex_`.
    void letGo(double atUs);
    std::optional<Frame> last_;
    /// Decoded frames not shown yet, oldest first.
    std::deque<Times> waiting_;
    std::deque<Stages> shown_;
    std::size_t decoded_{0};
    std::size_t dropped_{0};
    std::size_t late_{0};
    std::size_t presented_{0};
    std::size_t drawn_{0};
    /// The loop's presents into the window while streaming.
    std::size_t passes_{0};
    /// Takes after the first frame that had no new frame to show: the loop drew for another reason.
    std::size_t repeats_{0};
    /// Frames any packet of came, and the numbers of the first and the newest: the rest never came.
    std::size_t numbersSeen_{0};
    std::uint32_t firstNumber_{0};
    std::uint32_t newestNumber_{0};
    /// Decoded frames let go for a newer one, and frames decoded later than they were due.
    std::size_t overtaken_{0};
    std::size_t overdue_{0};
    /// How far apart the host sent the latest decoded frames, in milliseconds.
    std::deque<double> apart_;
    double lastSentUs_{0};
    std::string codec_{"none"};
    std::size_t switches_{0};
    /// Last, so it stops before what it uses goes.
    std::jthread decoding_;
};

} // namespace opensu::stream
