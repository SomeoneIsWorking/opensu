// guest_stream — the guest's end of one remote-play session: a UDP socket of its own, the seal for
// what it sends and the opener for what the host sends, heard only from the host's address. It
// pings five times a second, which keeps the session alive and measures the round trip and how far
// the host's clock is from its own, and with each ping reports what it received (`wire::Report`)
// for the host's measure of the link, and every 20 ms while a probe comes; it sends the player's
// pad, keys, pointer and pad mapping as they change and again with each ping, so a lost datagram is
// mended, and asks for a key frame when the video says one is needed. The session is over when the
// host says so, goes quiet, or the guest ends it (`end`, told to the host). A test run may ask the
// host to send through a slow link (`capLink`).
#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "lan/pairing_keys.hpp"
#include "packet_seal.hpp"
#include "rumble_relay.hpp"
#include "standing_queue.hpp"
#include "stream_priority.hpp"
#include "stream_wire.hpp"
#include "udp_socket.hpp"
#include "video_codec.hpp"

namespace opensu::stream {

class GuestStream {
  public:
    struct Setup {
        UdpAddress host;
        lan::StreamKeys keys;
        /// What the host sends of the game, called on the stream's thread with the time it came
        /// and how far the host's clock is ahead of this one's then. The video returns whether
        /// it wants a key frame.
        std::function<bool(const wire::VideoPacket&, std::uint64_t receivedUs,
                           std::int64_t hostAheadUs)>
            video;
        std::function<void(const wire::AudioPacket&, std::uint64_t receivedUs,
                           std::int64_t hostAheadUs)>
            audio;
        /// The codecs this guest decodes.
        VideoCodecs decoders{0};
        /// The way to the host. Over the internet the host is followed to whichever address a
        /// datagram opens from, and told of the queue that stands on the link.
        LinkWay way{LinkWay::Lan};
        /// The port to bind, 0 for a free one.
        std::uint16_t port{0};
    };

    /// Binds its UDP port and starts pinging the host; throws `std::system_error`.
    explicit GuestStream(Setup setup);
    ~GuestStream();
    GuestStream(const GuestStream&) = delete;
    GuestStream& operator=(const GuestStream&) = delete;
    GuestStream(GuestStream&&) = delete;
    GuestStream& operator=(GuestStream&&) = delete;

    /// The player's pad, keys and pointer as they stand now; sent when they changed. Any thread.
    void pad(const wire::PadState& state);
    /// The motion of the player's pad; sent when it changed. Any thread.
    void motion(const wire::PadMotion& motion);
    void keys(const wire::KeyState& state);
    void mouse(const wire::MouseState& state);
    /// The mapping the pad is played with.
    void mapping(const wire::PadMapping& mapping);
    /// The shape the host's picture is shown at, width over height; 0 for the frames' own. Any
    /// thread.
    [[nodiscard]] float shape() const;
    /// Whether a built-in runner's game scales by nearest neighbour; nothing for another game.
    /// Any thread.
    [[nodiscard]] std::optional<bool> nearest() const;
    /// Whether the host's game hides its cursor, as it does to lock the mouse. Any thread.
    [[nodiscard]] bool pointerHidden() const;
    /// The host's game's rumble for the pads here since the last call, oldest first. Any thread.
    [[nodiscard]] std::vector<gamepad::Rumble> takeRumble();
    /// The game's arcade panel as the host sent it (`touch::panelText`); empty for none. Any
    /// thread.
    [[nodiscard]] std::string panel() const;
    /// Whether the host's game can be suspended from here. Any thread.
    [[nodiscard]] bool canSuspend() const;
    /// Asks the host to suspend its game; the session ends once it is. Any thread.
    void suspendGame();
    /// Why the host did not suspend it when asked, once. Any thread.
    [[nodiscard]] std::optional<std::string> takeNotSuspended();
    /// The step of the game's start the host last named; empty before any. Any thread.
    [[nodiscard]] std::string stage() const;
    /// The pixels the picture is shown in, which the host fits what it sends to. Any thread.
    void showsIn(int width, int height);
    /// Asks the host for `framesPerSecond` frames a second, 0 for every one it captures. Any
    /// thread.
    void wantRate(std::uint8_t framesPerSecond);
    /// The frames a second this guest keeps up with (`GuestFit`), 0 for all; the host is asked
    /// for the slower of this and `wantRate`'s. Any thread.
    void keepsUpWith(std::uint8_t framesPerSecond);
    /// What the host gives up first when the link cannot carry it all; sent with each report.
    void prefer(StreamPriority priority);
    /// Stops offering `codec` to the host, which codes another from then on; false, and `codec`
    /// still offered, when it is the only one this guest decodes. Any thread.
    bool withdraw(VideoCodec codec);
    /// Takes at most `bitsPerSecond` from the host from now on, 0 for all: a test run's slow link.
    void capLink(std::uint64_t bitsPerSecond);

    /// Ends the session and tells the host `reason`. Any thread.
    void end(std::string_view reason);
    /// Why the session is over; nothing while it runs. Any thread.
    [[nodiscard]] std::optional<std::string> over() const;

    /// The round trip and the host's clock as of the fastest recent ping.
    struct Timing {
        /// Whether a pong came yet.
        bool known{false};
        std::uint64_t roundTripUs{0};
        /// The host's clock minus this one's, in microseconds.
        std::int64_t hostAheadUs{0};
        /// Bytes received in the last whole second.
        std::uint64_t bytesPerSecond{0};
    };
    [[nodiscard]] Timing timing() const;

  private:
    void receive(const std::stop_token& stop);
    void ping(const std::stop_token& stop);
    /// Opens a datagram out of the link that came at `receivedUs` and takes it; false when it did
    /// not open.
    bool take(std::string_view datagram, std::uint64_t receivedUs);
    /// Counts a probe datagram and how long it took. Holding `mutex_`.
    void tookProbe(const wire::Probe& probe, std::uint64_t receivedUs);
    void handle(const Opened& opened, std::uint64_t receivedUs);
    void send(PacketKind kind, std::string_view payload);
    void finish(std::string reason);
    /// Sends the input states held now.
    void sendInput();
    /// Sends what was received.
    void sendReport();

    Setup setup_;
    UdpSocket socket_;
    PacketOpener opener_;
    std::mutex sendMutex_;
    PacketSeal seal_;
    mutable std::mutex mutex_;
    std::condition_variable_any changed_;
    bool inputChanged_{false};
    std::optional<wire::PadState> pad_;
    std::optional<wire::PadMotion> motion_;
    std::optional<wire::KeyState> keys_;
    std::optional<wire::MouseState> mouse_;
    std::optional<wire::PadMapping> mapping_;
    /// What came from the host, for the report; on the receiving thread, read under `mutex_`.
    wire::Report received_;
    std::uint8_t wantedRate_{0};
    std::uint8_t keptUpRate_{0};
    StreamPriority priority_{StreamPriority::Balanced};
    /// Whether a withdrawal was refused, as it left no codec; said once.
    bool keptLast_{false};
    std::string stage_;
    std::string panel_;
    float shape_{0.0F};
    std::optional<bool> nearest_;
    bool pointerHidden_{false};
    bool canSuspend_{false};
    /// The host was asked to suspend the game, and why it did not.
    bool suspendAsked_{false};
    std::optional<std::string> notSuspended_;
    /// The host's rumble as heard, and what of it the pads here are yet to play; under `mutex_`.
    RumbleReplay rumbleHeard_;
    std::vector<gamepad::Rumble> rumble_;
    Timing timing_;
    /// The quickest probe datagram of the burst and since the last report, how long each took on
    /// the clocks as they are (one offset in both), and when the last report went; under `mutex_`.
    std::optional<std::int64_t> probeQuickest_;
    std::optional<std::int64_t> probeQuickestSinceReport_;
    std::uint64_t reportedUs_{0};
    /// One pong as heard: the round trip, when its ping went and the host's clock as it answered.
    struct PongSample {
        std::uint64_t roundTripUs{0};
        std::uint64_t pingUs{0};
        std::uint64_t hostUs{0};
    };
    /// The last pongs, on the receiving thread.
    std::deque<PongSample> pongs_;
    /// The link's queue, by the pongs; under `mutex_`.
    StandingQueue queue_;
    /// Where the host is; under `sendMutex_`.
    UdpAddress host_;
    /// When a key frame was last asked for, on the receiving thread.
    std::uint64_t keyAskedUs_{0};
    std::optional<std::string> over_;
    /// Last, so they stop before what they use goes.
    std::jthread receiver_;
    std::jthread pinger_;
};

} // namespace opensu::stream
