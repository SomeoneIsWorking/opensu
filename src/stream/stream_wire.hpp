// stream_wire — the payloads of remote play's datagrams (`PacketKind`), written and read, the one
// place each layout is. Integers are little-endian; times are microseconds on the sender's
// monotonic clock. Anything short or malformed reads as nothing. Pad, keys and pointer go as the
// whole state each time, so a lost datagram is mended by the next.
#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gamepad/forward_map.hpp"
#include "stream_priority.hpp"

namespace opensu::stream::wire {

/// Now on the monotonic clock the times are on, in microseconds.
[[nodiscard]] std::uint64_t nowMicros() noexcept;
/// `time` on that clock, in microseconds.
[[nodiscard]] std::uint64_t microsOf(std::chrono::steady_clock::time_point time) noexcept;

/// A guest's keepalive: when it was sent.
struct Ping {
    std::uint64_t sentUs{0};
};
[[nodiscard]] std::string write(const Ping& ping);
[[nodiscard]] std::optional<Ping> readPing(std::string_view payload);

/// The host's answer: the ping's time and the host's clock as it answered.
struct Pong {
    std::uint64_t pingUs{0};
    std::uint64_t hostUs{0};
};
[[nodiscard]] std::string write(const Pong& pong);
[[nodiscard]] std::optional<Pong> readPong(std::string_view payload);

/// Packet `part` of the `parts` of frame `frame`, `width` by `height`, coded with `codec`
/// (`VideoCodec`'s value); `key` when the frame needs none before it. Parts from `parts` on are the
/// frame's `parity` packets (`frame_parity`), and `lastBytes` is how long its last part is.
/// `capturedUs` is when the host
/// took the frame, `encodedUs` when the encoder had it and `sentUs` when its first packet went out.
struct VideoPacket {
    std::uint32_t frame{0};
    std::uint16_t width{0};
    std::uint16_t height{0};
    std::uint8_t codec{0};
    bool key{false};
    std::uint16_t part{0};
    std::uint16_t parts{0};
    std::uint16_t parity{0};
    std::uint16_t lastBytes{0};
    std::uint64_t capturedUs{0};
    std::uint64_t encodedUs{0};
    std::uint64_t sentUs{0};
    std::string data;
};
[[nodiscard]] std::string write(const VideoPacket& packet);
[[nodiscard]] std::optional<VideoPacket> readVideoPacket(std::string_view payload);
/// The bytes `write` puts before a video packet's data.
inline constexpr std::size_t videoHeaderBytes = 4 + 2 + 2 + 1 + 1 + 2 + 2 + 2 + 2 + 8 + 8 + 8;

/// One datagram of probe `burst`, the `index`th, sent at `sentUs` on the host's clock, padded to
/// `bytes` of payload.
struct Probe {
    std::uint32_t burst{0};
    std::uint32_t index{0};
    std::uint64_t sentUs{0};
};
[[nodiscard]] std::string write(const Probe& probe, std::size_t bytes);
[[nodiscard]] std::optional<Probe> readProbe(std::string_view payload);

/// What the guest received from the host since the session began: the datagrams that opened,
/// their sealed bytes and the newest counter among them; of the newest probe burst heard, its
/// number, the datagrams of it that came and how much longer the quickest of those since the last
/// report took than the quickest of the burst (the queue they met, `probeQueueUs`); the codecs it
/// decodes (bit `VideoCodec` value); the pixels it shows the picture in, 0 until it knows; the
/// frames a second it wants, 0 for every frame the host captures; and what the stream gives up
/// first (`StreamPriority`), Balanced from a guest that does not say; and over the internet the
/// queue that stands on the link (`StandingQueue`).
struct Report {
    std::uint8_t decoders{0};
    std::uint64_t datagrams{0};
    std::uint64_t bytes{0};
    std::uint64_t newest{0};
    std::uint32_t probeBurst{0};
    std::uint32_t probeDatagrams{0};
    std::uint32_t probeQueueUs{0};
    std::uint16_t pictureWidth{0};
    std::uint16_t pictureHeight{0};
    std::uint8_t framesPerSecond{0};
    StreamPriority priority{StreamPriority::Balanced};
    std::optional<std::uint32_t> queueUs{std::nullopt};

    bool operator==(const Report&) const = default;
};
[[nodiscard]] std::string write(const Report& report);
[[nodiscard]] std::optional<Report> readReport(std::string_view payload);

/// The guest's mapping for the pad it sends (`gamepad::ForwardMap`), with how long a modifier may
/// be held alone and still be a tap.
struct PadMapping {
    gamepad::ForwardMap map;
    std::chrono::milliseconds holdDelay{0};

    bool operator==(const PadMapping&) const = default;
};
[[nodiscard]] std::string write(const PadMapping& mapping);
[[nodiscard]] std::optional<PadMapping> readPadMapping(std::string_view payload);

/// One Opus packet of 48 kHz stereo sound, `sequence` counting packets.
struct AudioPacket {
    std::uint32_t sequence{0};
    std::uint64_t capturedUs{0};
    std::string data;
};
[[nodiscard]] std::string write(const AudioPacket& packet);
[[nodiscard]] std::optional<AudioPacket> readAudioPacket(std::string_view payload);

/// The guest's pad: the buttons held (bit `gamepad::Button` value), the sticks on the virtual
/// pad's scale and the triggers' travel.
struct PadState {
    std::uint32_t buttons{0};
    std::int16_t leftX{0};
    std::int16_t leftY{0};
    std::int16_t rightX{0};
    std::int16_t rightY{0};
    std::uint8_t leftTrigger{0};
    std::uint8_t rightTrigger{0};

    bool operator==(const PadState&) const = default;
};
[[nodiscard]] std::string write(const PadState& pad);
[[nodiscard]] std::optional<PadState> readPadState(std::string_view payload);

/// The motion of the guest's pad as its motion sensors last reported it (`gamepad::Motion`):
/// rotation in 1/1024 degree per second and acceleration in 1/8192 g, x y z as SDL takes them, and
/// the sensors' own time in microseconds.
struct PadMotion {
    std::array<std::int32_t, 3> gyro{};
    std::array<std::int32_t, 3> accel{};
    std::uint32_t timestampUs{0};

    bool operator==(const PadMotion&) const = default;
};
[[nodiscard]] std::string write(const PadMotion& motion);
[[nodiscard]] std::optional<PadMotion> readPadMotion(std::string_view payload);

/// The keys the guest holds, as SDL scancodes (USB HID usages); at most `heldKeys`.
inline constexpr std::size_t heldKeys = 16;
struct KeyState {
    std::vector<std::uint8_t> held;

    bool operator==(const KeyState&) const = default;
};
[[nodiscard]] std::string write(const KeyState& keys);
[[nodiscard]] std::optional<KeyState> readKeyState(std::string_view payload);

/// The guest's pointer over the picture, 0 to 65535 across each side; the buttons held (bit 0
/// left, 1 middle, 2 right), the wheel's notches and the relative motion in mouse counts, each
/// since the session began.
struct MouseState {
    std::uint16_t x{0};
    std::uint16_t y{0};
    std::uint8_t buttons{0};
    std::int32_t wheel{0};
    std::int32_t moveX{0};
    std::int32_t moveY{0};

    bool operator==(const MouseState&) const = default;
};
[[nodiscard]] std::string write(const MouseState& mouse);
[[nodiscard]] std::optional<MouseState> readMouseState(std::string_view payload);

/// The host's game's rumble on the guest's pad, `sequence` counting each new one: a resend of one
/// that plays until the next keeps the same number.
struct Rumble {
    std::uint32_t sequence{0};
    std::uint16_t strong{0};
    std::uint16_t weak{0};
    /// Milliseconds; 0 plays until the next.
    std::uint16_t length{0};
    std::uint16_t count{1};

    bool operator==(const Rumble&) const = default;
};
[[nodiscard]] std::string write(const Rumble& rumble);
[[nodiscard]] std::optional<Rumble> readRumble(std::string_view payload);

/// Why the session ended, said to the other side.
struct End {
    std::string reason;
};
[[nodiscard]] std::string write(const End& end);
[[nodiscard]] std::optional<End> readEnd(std::string_view payload);

/// A line of text for the player: at most an End's reason long, control characters as spaces.
[[nodiscard]] std::string readText(std::string_view payload);

} // namespace opensu::stream::wire
