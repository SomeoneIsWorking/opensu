// stream: remote play's sealed datagrams, their payloads, a host and guest session over loopback
// UDP, and the stage's one capture link shared by its subscribers.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifdef __linux__
#include <signal.h>
#include <unistd.h>
#endif

#include "coded_picture.hpp"
#include "lan/pairing_keys.hpp"
#include "stream/audience.hpp"
#include "stream/audio_codec.hpp"
#include "stream/capture_rate.hpp"
#include "stream/frame_pace.hpp"
#include "stream/frame_parity.hpp"
#include "stream/guest_audio.hpp"
#include "stream/guest_fit.hpp"
#include "stream/guest_stream.hpp"
#include "stream/host_stream.hpp"
#include "stream/host_video.hpp"
#include "stream/late_packets.hpp"
#include "stream/link_cap.hpp"
#include "stream/link_rate.hpp"
#include "stream/packet_seal.hpp"
#include "stream/playout_delay.hpp"
#include "stream/predicted_frames.hpp"
#include "stream/remote_reach.hpp"
#include "stream/rumble_relay.hpp"
#include "stream/stage_capture.hpp"
#include "stream/standing_queue.hpp"
#include "stream/stream_meter.hpp"
#include "stream/stream_priority.hpp"
#include "stream/stream_wire.hpp"
#include "stream/token_bucket.hpp"
#include "stream/udp_socket.hpp"
#include "stream/video_codec.hpp"
#include "stream/video_coder.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu;
using stream::PacketKind;
using test::captured;
using test::meanError;
using test::Nv12;
using test::packetsOf;
using test::testPicture;

[[noreturn]] void fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    std::exit(1);
}

void expect(bool condition, const char* what) {
    if (!condition) {
        fail(what);
    }
}

bool waitFor(const std::function<bool()>& holds) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{10};
    while (std::chrono::steady_clock::now() < until) {
        if (holds()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    return holds();
}

lan::StreamKeys keysFor(std::uint8_t fill) {
    const std::vector<std::uint8_t> secret(32, fill);
    const std::vector<std::uint8_t> guestSalt(16, 1);
    const std::vector<std::uint8_t> hostSalt(16, 2);
    return lan::streamKeys(secret, guestSalt, hostSalt);
}

void datagramsOpenOnce() {
    const lan::StreamKeys keys = keysFor(7);
    stream::PacketSeal seal{keys.guest};
    stream::PacketOpener opener{keys.guest};
    stream::PacketOpener stranger{keys.host};

    const std::string first = seal.seal(PacketKind::Pad, "pad");
    expect(first.size() == 3 + stream::sealOverhead, "a datagram is its payload and the overhead");
    expect(!stranger.open(first), "the other way's key does not open it");
    const std::optional<stream::Opened> opened = opener.open(first);
    expect(opened && opened->kind == PacketKind::Pad && opened->payload == "pad" &&
               opened->counter == 0,
           "the session's key opens it");
    expect(!opener.open(first), "and only once");

    std::string changed = seal.seal(PacketKind::Pad, "pad");
    changed.back() = static_cast<char>(static_cast<unsigned char>(changed.back()) ^ 1U);
    expect(!opener.open(changed), "a changed datagram does not open");
    std::string relabelled = seal.seal(PacketKind::Pad, "pad");
    relabelled[1] = static_cast<char>(PacketKind::End);
    expect(!opener.open(relabelled), "nor one whose kind was changed");
    for (const PacketKind kind : {PacketKind::Rumble, PacketKind::PadMotion}) {
        const std::optional<stream::Opened> newest = opener.open(seal.seal(kind, "x"));
        expect(newest && newest->kind == kind, "the newest kinds open too");
    }

    const std::string late = seal.seal(PacketKind::Video, "a");
    const std::string early = seal.seal(PacketKind::Video, "b");
    expect(opener.open(early) && opener.open(late), "reordered ones inside the window open");
    std::string lost;
    for (std::size_t i = 0; i <= stream::PacketOpener::window; ++i) {
        const std::string sealed = seal.seal(PacketKind::Video, "c");
        if (i == 0) {
            lost = sealed;
        } else {
            expect(opener.open(sealed).has_value(), "every new one opens");
        }
    }
    expect(!opener.open(lost), "one older than the window does not");
}

void payloadsReadAsWritten() {
    namespace wire = stream::wire;
    const wire::VideoPacket video{.frame = 9,
                                  .width = 1280,
                                  .height = 720,
                                  .codec = 2,
                                  .key = true,
                                  .part = 4,
                                  .parts = 7,
                                  .capturedUs = 1,
                                  .encodedUs = 2,
                                  .sentUs = 3,
                                  .data = "bits"};
    const std::optional<wire::VideoPacket> readVideo = wire::readVideoPacket(wire::write(video));
    expect(readVideo && readVideo->frame == 9 && readVideo->width == 1280 &&
               readVideo->height == 720 && readVideo->codec == 2 && readVideo->key &&
               readVideo->part == 4 && readVideo->parts == 7 && readVideo->capturedUs == 1 &&
               readVideo->encodedUs == 2 && readVideo->sentUs == 3 && readVideo->data == "bits",
           "a video packet reads as written");
    expect(!wire::readVideoPacket(wire::write(video).substr(0, wire::videoHeaderBytes)),
           "one with no data does not");
    wire::VideoPacket pastItsFrame = video;
    pastItsFrame.part = 7;
    expect(!wire::readVideoPacket(wire::write(pastItsFrame)), "nor a part past its frame's last");

    const std::string probe =
        wire::write(wire::Probe{.burst = 3, .index = 41, .sentUs = 1ULL << 40U}, 1428);
    const std::optional<wire::Probe> readProbe = wire::readProbe(probe);
    expect(probe.size() == 1428 && readProbe && readProbe->burst == 3 && readProbe->index == 41 &&
               readProbe->sentUs == 1ULL << 40U,
           "a probe reads as written, padded to its size");
    const wire::Report report{.decoders = 5,
                              .datagrams = 1U << 20U,
                              .bytes = 1ULL << 40U,
                              .newest = 77,
                              .probeBurst = 2,
                              .probeDatagrams = 900,
                              .probeQueueUs = 4100,
                              .pictureWidth = 1920,
                              .pictureHeight = 1262,
                              .framesPerSecond = 30,
                              .priority = stream::StreamPriority::Quality};
    expect(wire::readReport(wire::write(report)) == report, "a report reads as written");
    std::string older = wire::write(report);
    older.pop_back();
    const std::optional<wire::Report> fromOlder = wire::readReport(older);
    expect(fromOlder && fromOlder->framesPerSecond == 30 &&
               fromOlder->priority == stream::StreamPriority::Balanced,
           "an older guest's report, with no priority, reads as Balanced");

    using gamepad::Button;
    const wire::PadMapping mapping{
        .map = gamepad::ForwardMap{.buttons = {{Button::A, {Button::B}},
                                               {Button::X, {}},
                                               {Button::L2, {Button::R1, Button::R2}}},
                                   .chords = {{gamepad::Chord{.modifier = Button::Select,
                                                              .trigger = Button::Start},
                                               {Button::L3}}}},
        .holdDelay = std::chrono::milliseconds{500}};
    expect(wire::readPadMapping(wire::write(mapping)) == mapping,
           "a mapping reads as written: swapped, unsent and chorded buttons");
    expect(!wire::readPadMapping(wire::write(mapping) + "x"), "a longer one does not");

    const wire::PadMapping handheld{
        .map = gamepad::ForwardMap{
            .buttons = {{Button::R1, {Button::X}}, {Button::L4, {Button::Guide}}},
            .chords = {
                {gamepad::Chord{.modifier = Button::Guide, .trigger = Button::Y}, {Button::Guide}},
                {gamepad::Chord{.modifier = Button::QuickMenu, .trigger = Button::R5},
                 {Button::A}}}}};
    expect(wire::readPadMapping(wire::write(handheld)) == handheld,
           "back buttons, Guide and quick settings read as written");
    std::string newer = wire::write(mapping);
    // The first entry's button, after the hold delay and the count.
    newer.at(5) = '\x7f';
    const std::optional<wire::PadMapping> known = wire::readPadMapping(newer);
    expect(known && !known->map.buttons.contains(Button::A) &&
               known->map.buttons.contains(Button::X) && known->map.chords == mapping.map.chords,
           "a button of a newer guest's is left out, the rest of its mapping is kept");

    const wire::PadState pad{.buttons = 0x81,
                             .leftX = -32768,
                             .leftY = 32767,
                             .rightX = -1,
                             .rightY = 1,
                             .leftTrigger = 255,
                             .rightTrigger = 3};
    expect(wire::readPadState(wire::write(pad)) == pad, "a pad reads as written");
    expect(!wire::readPadState(wire::write(pad) + "x"), "a longer pad does not");
    const wire::Rumble rumble{
        .sequence = 7, .strong = 0xffff, .weak = 3, .length = 250, .count = 2};
    expect(wire::readRumble(wire::write(rumble)) == rumble, "a rumble reads as written");
    const wire::PadMotion motion{.gyro = {-2147483647 - 1, 2147483647, -1},
                                 .accel = {8192, -8192, 0},
                                 .timestampUs = 0xfffffffeU};
    expect(wire::readPadMotion(wire::write(motion)) == motion, "a pad's motion reads as written");
    expect(!wire::readPadMotion(wire::write(motion) + "x"), "a longer motion does not");
    expect(!wire::readPadMotion(wire::write(motion).substr(1)), "nor a shorter one");
    expect(!wire::readRumble(wire::write(rumble).substr(1)), "a short rumble does not");

    const wire::KeyState keys{{4, 5, 225}};
    expect(wire::readKeyState(wire::write(keys)) == keys, "held keys read as written");
    std::string tooMany(1, static_cast<char>(wire::heldKeys + 1));
    tooMany.append(wire::heldKeys + 1, '\x04');
    expect(!wire::readKeyState(tooMany), "more than a keyboard rolls over does not");

    const wire::MouseState mouse{
        .x = 65535, .y = 2, .buttons = 5, .wheel = -3, .moveX = -70000, .moveY = 12};
    expect(wire::readMouseState(wire::write(mouse)) == mouse, "a pointer reads as written");

    const std::optional<wire::End> end = wire::readEnd("over\nand out");
    expect(end && end->reason == "over and out", "an end's reason keeps no control characters");
}

void rumbleSurvivesLostDatagrams() {
    using opensu::gamepad::Rumble;
    using opensu::stream::RumbleReplay;
    using opensu::stream::RumbleSend;
    namespace wire = opensu::stream::wire;
    using namespace std::chrono_literals;
    RumbleSend send;
    RumbleReplay replay;
    const RumbleSend::Clock::time_point start{};
    expect(!send.due(start), "nothing is sent before the game rumbles");

    send.take(Rumble{.strong = 100, .weak = 50, .length = 0});
    const std::optional<wire::Rumble> first = send.due(start);
    if (!first) {
        fail("a new rumble goes at once");
    }
    expect(first->strong == 100 && !send.due(start + 100ms),
           "a new rumble goes at once, and not again within the resend time");
    const std::optional<Rumble> played = replay.heard(*first);
    expect(played && played->strong == 100 && played->length == RumbleReplay::heldFor,
           "one that goes on plays for a while at a time");
    const std::optional<wire::Rumble> again = send.due(start + 300ms);
    if (!again) {
        fail("while it goes on it is sent again");
    }
    expect(again->sequence == first->sequence,
           "while it goes on it is sent again, as the same rumble");
    expect(replay.heard(*again).has_value(), "and each repeat keeps the pads going");

    send.take(Rumble{.strong = 10, .weak = 0, .length = 200});
    const std::optional<wire::Rumble> timed = send.due(start + 310ms);
    if (!timed) {
        fail("a timed rumble is sent");
    }
    expect(timed->sequence != first->sequence && replay.heard(*timed),
           "a timed rumble is a new one and plays");
    expect(!send.due(start + 900ms) && !replay.heard(*timed),
           "a timed rumble is sent once and a repeat of it is not played twice");

    send.take(Rumble{});
    const std::optional<wire::Rumble> stop = send.due(start + 1s);
    expect(stop && replay.heard(*stop) && replay.heard(*stop) == std::nullopt,
           "a stop is played once");
    expect(send.due(start + 1300ms).has_value() && !send.due(start + 3s),
           "a stop is repeated for a while in case it was lost, then no more");
}

void aSessionCarriesInputAndEnds() {
    std::mutex mutex;
    std::optional<stream::wire::PadState> heard;
    std::optional<stream::wire::PadMotion> moved;
    std::vector<std::string> pictures;
    std::optional<stream::wire::PadMapping> mapped;
    const stream::VideoCodecs pyroWave = stream::codecBit(stream::VideoCodec::PyroWave);
    stream::HostStream host{
        stream::HostStream::Setup{.keys = keysFor(3),
                                  .guest = "Desk",
                                  .pad =
                                      [&](const stream::wire::PadState& pad) {
                                          const std::lock_guard lock{mutex};
                                          heard = pad;
                                      },
                                  .motion =
                                      [&](const stream::wire::PadMotion& motion) {
                                          const std::lock_guard lock{mutex};
                                          moved = motion;
                                      },
                                  .keyboard = {},
                                  .mouse = {},
                                  .mapping =
                                      [&](const stream::wire::PadMapping& mapping) {
                                          const std::lock_guard lock{mutex};
                                          mapped = mapping;
                                      },
                                  .encoders = pyroWave}};
    const std::optional<stream::UdpAddress> address = stream::udpAddress("127.0.0.1", host.port());
    if (!address || host.port() == 0) {
        fail("the host takes packets on a port of its own");
    }

    // Someone else's session is not heard; the host waits for its own guest.
    stream::GuestStream stranger{stream::GuestStream::Setup{
        .host = *address, .keys = keysFor(4), .video = {}, .audio = {}, .decoders = pyroWave}};
    stranger.pad(stream::wire::PadState{.buttons = 2});
    std::this_thread::sleep_for(std::chrono::milliseconds{300});
    expect(!host.joined(), "a datagram sealed with other keys is no guest");

    stream::GuestStream guest{stream::GuestStream::Setup{
        .host = *address,
        .keys = keysFor(3),
        .video =
            [&](const stream::wire::VideoPacket& packet, std::uint64_t /*receivedUs*/,
                std::int64_t /*hostAheadUs*/) {
                const std::lock_guard lock{mutex};
                pictures.push_back(packet.data);
                return false;
            },
        .audio = {},
        .decoders = pyroWave}};
    const stream::wire::PadMapping swapped{
        .map = gamepad::ForwardMap{.buttons = {{gamepad::Button::A, {gamepad::Button::B}}},
                                   .chords = {}},
        .holdDelay = std::chrono::milliseconds{500}};
    guest.mapping(swapped);
    guest.pad(stream::wire::PadState{.buttons = 1, .leftX = 100});
    expect(waitFor([&] {
               const std::lock_guard lock{mutex};
               return heard && heard->buttons == 1 && heard->leftX == 100;
           }),
           "the guest's pad reaches the host");
    expect(host.joined(), "and the host knows its guest");
    const stream::wire::PadMotion tilted{
        .gyro = {1024, -2048, 0}, .accel = {0, 8192, -100}, .timestampUs = 5000};
    guest.motion(tilted);
    expect(waitFor([&] {
               const std::lock_guard lock{mutex};
               return moved == tilted;
           }),
           "the guest's pad's motion reaches the host");
    expect(waitFor([&guest] {
               return guest.timing().known;
           }),
           "the guest's pings are answered");
    expect(guest.timing().roundTripUs < 1000000, "over loopback in well under a second");
    expect(waitFor([&] {
               const std::lock_guard lock{mutex};
               return mapped == swapped;
           }),
           "the guest's mapping reaches the host");
    expect(waitFor([&host] {
               return host.plan().has_value();
           }) &&
               host.plan().value_or(stream::LinkPlan{.codec = stream::VideoCodec::H264}).codec ==
                   stream::VideoCodec::PyroWave,
           "the host probes the link and codes with PyroWave over loopback");
    std::printf("stream: loopback %s\n", host.linkSummary().c_str());

    host.send(PacketKind::Video,
              stream::wire::write(stream::wire::VideoPacket{
                  .frame = 1, .width = 2, .height = 2, .parts = 1, .data = "frame"}));
    expect(waitFor([&] {
               const std::lock_guard lock{mutex};
               return pictures.size() == 1 && pictures.front() == "frame";
           }),
           "what the host sends reaches the guest");
    host.send(PacketKind::Rumble,
              stream::wire::write(stream::wire::Rumble{.sequence = 1, .strong = 900, .length = 0}));
    std::vector<gamepad::Rumble> rumbled;
    expect(waitFor([&] {
               for (const gamepad::Rumble& rumble : guest.takeRumble()) {
                   rumbled.push_back(rumble);
               }
               return !rumbled.empty() && rumbled.front().strong == 900;
           }),
           "the host's game's rumble reaches the guest");
    expect(!stranger.over() || stranger.over()->find("stopped answering") != std::string::npos,
           "the stranger is never answered");

    guest.end("the player ended remote play");
    expect(waitFor([&host] {
               return host.over().has_value();
           }) &&
               host.over().value_or("").find("the player ended remote play") != std::string::npos,
           "the guest's end ends the host's side, with its reason");
}

void theHostsEndReachesTheGuest() {
    const stream::VideoCodecs pyroWave = stream::codecBit(stream::VideoCodec::PyroWave);
    stream::HostStream host{stream::HostStream::Setup{.keys = keysFor(5),
                                                      .guest = "Desk",
                                                      .pad = {},
                                                      .motion = {},
                                                      .keyboard = {},
                                                      .mouse = {},
                                                      .mapping = {},
                                                      .encoders = pyroWave}};
    const std::optional<stream::UdpAddress> address = stream::udpAddress("127.0.0.1", host.port());
    if (!address) {
        fail("the host takes packets on a port of its own");
    }
    stream::GuestStream guest{stream::GuestStream::Setup{
        .host = *address, .keys = keysFor(5), .video = {}, .audio = {}, .decoders = pyroWave}};
    expect(waitFor([&host] {
               return host.joined();
           }),
           "the guest's first ping joins it");
    expect(!guest.canSuspend(), "a guest suspends nothing until the host says it can");
    host.send(PacketKind::Suspend, "1");
    expect(waitFor([&guest] {
               return guest.canSuspend();
           }),
           "the host says its game can be suspended");
    guest.suspendGame();
    expect(waitFor([&host] {
               return host.takeSuspend();
           }) &&
               !host.over(),
           "the guest's ask to suspend reaches the host, and the session goes on until it is done");
    host.send(PacketKind::Suspend, "-Not in a cutscene");
    expect(waitFor([&guest] {
               return guest.takeNotSuspended() == "Not in a cutscene";
           }),
           "why it was not suspended reaches the guest that asked");
    host.end("the game ended");
    expect(waitFor([&guest] {
               return guest.over().has_value();
           }) &&
               guest.over().value_or("").find("the game ended") != std::string::npos,
           "the host's end ends the guest's side, with its reason");
}

/// A game that ends at once is over before the guest's first packet has come.
void anEndBeforeTheGuestCameIsToldAsItComes() {
    stream::HostStream host{stream::HostStream::Setup{.keys = keysFor(6),
                                                      .guest = "Desk",
                                                      .pad = {},
                                                      .motion = {},
                                                      .keyboard = {},
                                                      .mouse = {},
                                                      .mapping = {},
                                                      .encoders = 0}};
    const std::optional<stream::UdpAddress> address = stream::udpAddress("127.0.0.1", host.port());
    if (!address) {
        fail("the host takes packets on a port of its own");
    }
    expect(!host.ending(), "a session that waits for its guest goes on");
    host.end("the game ended");
    host.end("a later reason");
    expect(host.ending() && !host.over(), "the host waits for the guest it has to tell");
    stream::GuestStream guest{stream::GuestStream::Setup{
        .host = *address, .keys = keysFor(6), .video = {}, .audio = {}, .decoders = 0}};
    expect(waitFor([&guest] {
               return guest.over().has_value();
           }) &&
               guest.over() == "the game ended",
           "the guest hears why the game is over");
    expect(waitFor([&host] {
               return host.over().has_value();
           }) &&
               host.over() == "the game ended",
           "and the host's side is over too");
}

void aPictureHoldsEveryPixelOfTheGame() {
    const auto coded = [](stream::PictureSize screen, stream::PictureSize game) {
        const stream::PictureSize size = stream::HostVideo::worthCoding(screen, game);
        return std::pair{size.width, size.height};
    };
    expect(coded({3840, 2160}, {1280, 720}) == std::pair{1280, 720},
           "a small game is not coded larger than it is");
    expect(coded({1920, 1200}, {1920, 1080}) == std::pair{1920, 1200},
           "a game with bars above and below keeps its full width");
    expect(coded({864, 1920}, {1280, 720}) == std::pair{864, 1920},
           "a game across an upright phone is coded as wide as the phone");
    expect(coded({1920, 1200}, {960, 540}) == std::pair{960, 600}, "with the bars at its scale");
    expect(coded({1280, 800}, {0, 0}) == std::pair{1280, 800}, "an unknown game limits nothing");
}

void withdrawingKeepsTheLastCodec() {
    const std::optional<stream::UdpAddress> address = stream::udpAddress("127.0.0.1", 9);
    if (!address) {
        fail("a loopback address reads");
    }
    const auto pyroWave = stream::codecBit(stream::VideoCodec::PyroWave);
    stream::GuestStream alone{stream::GuestStream::Setup{
        .host = *address, .keys = keysFor(7), .video = {}, .audio = {}, .decoders = pyroWave}};
    expect(!alone.withdraw(stream::VideoCodec::PyroWave),
           "a guest that decodes only PyroWave keeps offering it");
    stream::GuestStream both{
        stream::GuestStream::Setup{.host = *address,
                                   .keys = keysFor(8),
                                   .video = {},
                                   .audio = {},
                                   .decoders = stream::adding(pyroWave, stream::VideoCodec::Hevc)}};
    expect(both.withdraw(stream::VideoCodec::PyroWave),
           "a guest with a hardware codec stops offering PyroWave");
}

void noCommonCodecEndsTheSession() {
    stream::HostStream host{
        stream::HostStream::Setup{.keys = keysFor(6),
                                  .guest = "Tablet",
                                  .pad = {},
                                  .motion = {},
                                  .keyboard = {},
                                  .mouse = {},
                                  .mapping = {},
                                  .encoders = stream::codecBit(stream::VideoCodec::PyroWave)}};
    const std::optional<stream::UdpAddress> address = stream::udpAddress("127.0.0.1", host.port());
    if (!address) {
        fail("the host takes packets on a port of its own");
    }
    stream::GuestStream guest{
        stream::GuestStream::Setup{.host = *address,
                                   .keys = keysFor(6),
                                   .video = {},
                                   .audio = {},
                                   .decoders = stream::codecBit(stream::VideoCodec::Hevc)}};
    expect(waitFor([&guest] {
               return guest.over().has_value();
           }) &&
               guest.over().value_or("").find("no video format") != std::string::npos,
           "a guest that can decode nothing the host codes is told so");
}

/// A PyroWave rate a wired link carries.
constexpr std::uint64_t pyroWaveRate = 150'000'000;

#ifndef __APPLE__
void picturesSurviveTheCodec() {
    const Nv12 source = testPicture(256, 144);
    const std::unique_ptr<stream::VideoEncoder> encoder =
        stream::openEncoder(stream::VideoCodec::PyroWave);
    const stream::CodedFrame coded = encoder->encode(captured(source), pyroWaveRate, false);
    expect(coded.key, "every PyroWave frame stands on its own");
    expect(coded.packets.size() > 1, "a picture is cut into several packets");
    for (const std::string& packet : coded.packets) {
        expect(!packet.empty() && packet.size() <= stream::videoPacketBytes(stream::LinkWay::Lan),
               "each fits one datagram");
    }
    const std::vector<stream::wire::VideoPacket> packets =
        packetsOf(coded, 1, source, stream::VideoCodec::PyroWave);

    const std::unique_ptr<stream::VideoDecoder> decoder =
        stream::openDecoder(stream::VideoCodec::PyroWave);
    expect(decoder->intraOnly(), "and so may be skipped");
    for (std::size_t i = 0; i + 1 < packets.size(); ++i) {
        expect(!decoder->push(packets[i]), "a frame is not whole before its last packet");
    }
    expect(decoder->push(packets.back()), "and is once all of them came");
    stream::Picture decoded;
    expect(decoder->decode(decoded, stream::PictureMemory::Cpu), "a whole frame decodes");
    expect(decoded.width == 256 && decoded.height == 144 &&
               decoded.rgba.size() == std::size_t{256} * 144 * 4,
           "at its own size");
    const double error = meanError(source, decoded.rgba);
    std::printf("stream: pyrowave mean error %.3f over %zu packets\n", error, packets.size());
    expect(error < 2.0, "the decoded picture is the one coded, to within the codec's loss");

    const std::vector<stream::wire::VideoPacket> next =
        packetsOf(encoder->encode(captured(source), pyroWaveRate, false), 2, source,
                  stream::VideoCodec::PyroWave);
    for (std::size_t i = 1; i < next.size(); ++i) {
        expect(!decoder->push(next[i]), "a frame missing a packet is never whole");
    }
    bool whole = false;
    for (const stream::wire::VideoPacket& packet :
         packetsOf(encoder->encode(captured(source), pyroWaveRate, false), 3, source,
                   stream::VideoCodec::PyroWave)) {
        whole = decoder->push(packet);
    }
    expect(whole, "and the next frame drops it and decodes");
}
#endif

/// macOS has no PyroWave encoder, so its decoder is checked on a frame coded on Linux.
void aPictureCodedElsewhereDecodes() {
    const std::unique_ptr<stream::VideoDecoder> decoder =
        stream::openDecoder(stream::VideoCodec::PyroWave);
    bool whole = false;
    for (const stream::wire::VideoPacket& packet : test::readPackets(OPENSU_CODED_PICTURE)) {
        whole = decoder->push(packet);
    }
    expect(whole, "its last packet makes the frame whole");
    stream::Picture decoded;
    expect(decoder->decode(decoded, stream::PictureMemory::Cpu), "the frame decodes");
    const double error = meanError(testPicture(256, 144), decoded.rgba);
    std::printf("stream: coded elsewhere, mean error %.3f\n", error);
    expect(error < 2.0, "to the picture that was coded");
}

/// What `rgbFrom` makes of one sample, in 0 to 255.
std::array<double, 3> onTheGpu(stream::YcbcrCoding coding, std::array<std::uint8_t, 3> sample) {
    const gpu2d::YcbcrToRgb by = stream::rgbFrom(coding);
    const auto row = [&sample](const float (&values)[4]) {
        double sum = values[3];
        for (std::size_t i = 0; i < 3; ++i) {
            sum += values[i] * static_cast<double>(sample.at(i)) / 255.0;
        }
        return std::clamp(sum, 0.0, 1.0) * 255.0;
    };
    return {row(by.red), row(by.green), row(by.blue)};
}

void aPictureKeepsItsColoursInEveryCoding() {
    using enum stream::YcbcrMatrix;
    struct Red {
        stream::YcbcrCoding coding;
        std::array<std::uint8_t, 3> sample;
    };
    // Pure red as each standard codes it.
    const std::array reds{Red{{.matrix = Bt709, .fullRange = true}, {54, 99, 255}},
                          Red{{.matrix = Bt709, .fullRange = false}, {63, 102, 240}},
                          Red{{.matrix = Bt601, .fullRange = true}, {76, 85, 255}},
                          Red{{.matrix = Bt601, .fullRange = false}, {81, 90, 240}}};
    for (const auto& [coding, sample] : reds) {
        const std::vector<std::uint8_t> luma(4, sample[0]);
        const std::array<std::uint8_t, 2> chroma{sample[1], sample[2]};
        std::vector<std::uint8_t> rgba;
        stream::rgbaFromYcbcr(stream::YcbcrPlanes{.luma = luma,
                                                  .blue = chroma,
                                                  .red = std::span{chroma}.subspan(1),
                                                  .width = 2,
                                                  .height = 2,
                                                  .lumaStride = 2,
                                                  .chromaStride = 2,
                                                  .chromaStep = 2,
                                                  .coding = coding},
                              rgba);
        const std::array<double, 3> gpu = onTheGpu(coding, sample);
        constexpr std::array<int, 3> red{255, 0, 0};
        for (std::size_t i = 0; i < red.size(); ++i) {
            expect(std::abs(rgba.at(i) - red.at(i)) <= 3, "red reads back as red");
            expect(std::abs(gpu.at(i) - rgba.at(i)) <= 1.0, "the same on the GPU as on the CPU");
        }
    }
}

/// `stream_test --write-coded-picture pyrowave|h264|hevc|av1 FILE` remakes `coded_picture*.bin` on
/// a system that codes them: one key frame of `testPicture`.
void writeCodedPicture(std::string_view codecName, const char* path) {
    const Nv12 source = testPicture(256, 144);
    for (const stream::VideoCodec codec : {stream::VideoCodec::PyroWave, stream::VideoCodec::H264,
                                           stream::VideoCodec::Hevc, stream::VideoCodec::Av1}) {
        if (stream::nameOf(codec) != codecName) {
            continue;
        }
        const std::unique_ptr<stream::VideoEncoder> encoder = stream::openEncoder(codec);
        const stream::CodedFrame coded =
            encoder->takesPictures()
                ? encoder->encodePicture(stream::gpuPicture(captured(source)), 20'000'000, true)
                : encoder->encode(captured(source), pyroWaveRate, false);
        test::writePackets(path, packetsOf(coded, 1, source, codec));
        return;
    }
    fail("no such codec");
}

/// Each hardware codec this machine both codes and decodes, over pictures that move: only key
/// frames stand alone, and after a lost packet nothing decodes until the next key frame.
void picturesSurviveTheHardwareCodecs() {
    const stream::VideoCodecs both = stream::encodableHere() & stream::decodableHere();
    for (const stream::VideoCodec codec : stream::hardwareCodecs) {
        if (!stream::holds(both, codec)) {
            std::printf("stream: %s is not coded and decoded here\n",
                        std::string{stream::nameOf(codec)}.c_str());
            continue;
        }
        constexpr std::uint64_t rate = 20'000'000;
        const std::unique_ptr<stream::VideoEncoder> encoder = stream::openEncoder(codec);
        const std::unique_ptr<stream::VideoDecoder> decoder = stream::openDecoder(codec);
        expect(!decoder->intraOnly(), "a hardware codec's frames build on the ones before");
        Nv12 source = testPicture(320, 192);
        std::size_t decodedFrames = 0;
        double worst = 0;
        bool lostOne = false;
        bool heldAfterLoss = true;
        for (std::uint32_t number = 1; number <= 40; ++number) {
            // The picture scrolls, so each frame differs from the last.
            std::rotate(source.luma.begin(), source.luma.begin() + 3, source.luma.end());
            const bool key = number == 1 || number == 30;
            const stream::CodedFrame coded =
                encoder->encodePicture(stream::gpuPicture(captured(source)), rate, key);
            expect(coded.key == key, "a key frame comes when asked for, and only then");
            std::vector<stream::wire::VideoPacket> packets =
                packetsOf(coded, number, source, codec);
            if (number == 20 && packets.size() > 1) {
                packets.erase(packets.begin());
                lostOne = true;
            }
            if (number == 25) {
                expect(decoder->awaitingKey(), "a loss leaves the decoder waiting for a key frame");
            }
            for (const stream::wire::VideoPacket& packet : packets) {
                if (!decoder->push(packet)) {
                    continue;
                }
                stream::Picture decoded;
                if (!decoder->decode(decoded, stream::PictureMemory::Cpu)) {
                    continue;
                }
                ++decodedFrames;
                if (lostOne && number >= 20 && number < 30) {
                    heldAfterLoss = false;
                }
                // The hardware codec gives a frame as it is coded, no frame behind.
                worst = std::max(worst, meanError(source, decoded.rgba));
            }
        }
        expect(!decoder->awaitingKey(), "the key frame after the loss ends the wait");
        std::printf("stream: %s decoded %zu of 40 frames, worst mean error %.3f\n",
                    std::string{stream::nameOf(codec)}.c_str(), decodedFrames, worst);
        expect(heldAfterLoss, "after a loss nothing decodes until the next key frame");
        expect(decodedFrames >= 29, "every other frame decodes");
        expect(worst < 6.0, "each is the picture coded, to within the codec's loss");
    }
}

/// The guest received `datagrams` of `sent` the host sealed, each `bytes` long, by `atUs`.
stream::wire::Report reported(std::uint64_t sent, std::uint64_t datagrams, std::uint64_t bytes,
                              stream::VideoCodecs decoders) {
    return stream::wire::Report{.decoders = decoders,
                                .datagrams = datagrams,
                                .bytes = datagrams * bytes,
                                .newest = sent,
                                .probeBurst = 0,
                                .probeDatagrams = 0,
                                .probeQueueUs = 0};
}

/// A probe as the guest sees it while `drive` runs: its burst, the datagrams sent and its rate now.
struct Probed {
    std::uint32_t burst{0};
    std::uint32_t sent{0};
    std::uint64_t bitsPerSecond{0};
};

/// Drives `link`'s probe from `fromUs` to `toUs` in 1 ms steps, sending what it asks for, and every
/// 20 ms hears `report` of what was sent so far: the rates the probe asked for, the last first.
template <typename Report>
std::vector<std::uint64_t> drive(stream::LinkRate& link, std::uint64_t fromUs, std::uint64_t toUs,
                                 const Report& report) {
    std::vector<std::uint64_t> rates;
    std::uint32_t sent = 0;
    std::uint32_t burst = 0;
    double owed = 0;
    for (std::uint64_t now = fromUs; now <= toUs; now += 1000) {
        if (const std::optional<stream::LinkRate::Probing> probing = link.probe(now)) {
            burst = probing->burst;
            rates.push_back(probing->bitsPerSecond);
            owed += static_cast<double>(probing->bitsPerSecond) / 8 / 1000 /
                    static_cast<double>(stream::probeDatagramBytes(stream::LinkWay::Lan));
            const auto count = static_cast<std::uint32_t>(owed);
            owed -= count;
            sent += count;
            link.probed(burst, count);
        }
        if ((now - fromUs) % 20'000 == 0 && burst != 0) {
            link.report(report(Probed{.burst = burst,
                                      .sent = sent,
                                      .bitsPerSecond = rates.empty() ? 0 : rates.back()}),
                        now);
        }
    }
    std::ranges::reverse(rates);
    return rates;
}

/// A frame of 130 packets over three blocks, sent to a decoder's frames without those in `lost`.
bool arrivesWhole(stream::PredictedFrames& frames, std::uint32_t number,
                  const std::set<std::size_t>& lost) {
    std::vector<std::string> parts;
    for (std::size_t i = 0; i < 130; ++i) {
        std::string part(stream::videoPacketBytes(stream::LinkWay::Lan), '\0');
        for (std::size_t at = 0; at < part.size(); ++at) {
            part[at] = static_cast<char>((at * 31 + i * 7 + number) % 251);
        }
        parts.push_back(std::move(part));
    }
    parts.back().resize(77);
    const std::vector<std::string> parity = stream::parityOf(parts);
    expect(parity.size() == stream::parityFor(parts.size()), "parity is as long as promised");
    stream::wire::VideoPacket packet{.frame = number,
                                     .width = 2,
                                     .height = 2,
                                     .key = number == 1,
                                     .parts = static_cast<std::uint16_t>(parts.size()),
                                     .parity = static_cast<std::uint16_t>(parity.size()),
                                     .lastBytes = 77,
                                     .data = {}};
    bool whole = false;
    for (std::size_t i = 0; i < parts.size() + parity.size(); ++i) {
        packet.part = static_cast<std::uint16_t>(i);
        packet.data = i < parts.size() ? parts[i] : parity[i - parts.size()];
        if (!lost.contains(i) && frames.push(packet)) {
            whole = true;
        }
    }
    std::string all;
    for (const std::string& part : parts) {
        all += part;
    }
    return whole && frames.coded() == all;
}

void lostPacketsComeBackFromParity() {
    stream::PredictedFrames frames;
    expect(arrivesWhole(frames, 1, {}), "a frame nothing was lost from is whole");
    std::set<std::size_t> lost{64, 129};
    for (std::size_t i = 0; i < 13; ++i) {
        lost.insert(i * 4);
    }
    expect(arrivesWhole(frames, 2, lost), "as much as a block's parity comes back, the last too");
    expect(!frames.awaitingKey(), "and the next frame still has its reference");
    lost.insert(1);
    expect(!arrivesWhole(frames, 3, lost), "one packet more than the parity is a frame lost");
    expect(!arrivesWhole(frames, 4, {}), "and what follows waits for a key frame");
    expect(frames.awaitingKey(), "which the decoder asks for");
}

void aCalmPictureKeepsItsRateAfterALoss() {
    using stream::VideoCodec;
    const stream::VideoCodecs hevc = stream::codecBit(VideoCodec::Hevc);
    stream::LinkRate link{hevc};
    const std::vector<std::uint64_t> probed = drive(link, 0, 1'000'000, [&](const Probed& burst) {
        stream::wire::Report back = reported(burst.sent, burst.sent, 0, hevc);
        back.probeBurst = burst.burst;
        back.probeDatagrams = burst.sent;
        return back;
    });
    expect(!probed.empty() && link.plan() && link.plan()->bitsPerSecond == stream::hardwareTop,
           "a clean opening probe plans the hardware codec's top rate");
    std::uint64_t now = 3'000'000;
    std::uint64_t sent = 0;
    std::uint64_t received = 0;
    for (int tick = 0; tick < 40; ++tick) {
        now += 100'000;
        sent += 10;
        received += 9;
        link.report(reported(sent, received, received * 100, hevc), now);
    }
    const std::optional<stream::LinkPlan> plan = link.plan();
    expect(
        plan && plan->bitsPerSecond >= stream::hardwareTop / 3,
        "a loss on a calm picture backs off from the plan, not down to what it happened to send");
}

/// A link that carries a third of the plan: once it has lost most of it for three windows, the plan
/// falls to what arrived, not a quarter at a time.
void aFullLinkFallsToWhatArrives() {
    using stream::VideoCodec;
    const stream::VideoCodecs hevc = stream::codecBit(VideoCodec::Hevc);
    stream::LinkRate link{hevc};
    drive(link, 0, 1'000'000, [&](const Probed& burst) {
        stream::wire::Report back = reported(burst.sent, burst.sent, 0, hevc);
        back.probeBurst = burst.burst;
        back.probeDatagrams = burst.sent;
        return back;
    });
    const std::uint64_t planned = link.plan().value().bitsPerSecond;
    const double carried = static_cast<double>(planned) / 3;
    constexpr double datagramBytes = 1428;
    std::uint64_t now = 3'000'000;
    double sent = 0;
    double received = 0;
    for (int tick = 0; tick < 50; ++tick) {
        now += 100'000;
        const double rate = static_cast<double>(link.plan().value().bitsPerSecond);
        const double datagrams = rate / 8 / datagramBytes / 10;
        sent += datagrams;
        received += datagrams * std::min(1.0, carried / rate);
        link.report(reported(static_cast<std::uint64_t>(sent), static_cast<std::uint64_t>(received),
                             static_cast<std::uint64_t>(datagramBytes), hevc),
                    now);
    }
    const double fell = static_cast<double>(link.plan().value().bitsPerSecond);
    std::printf("stream: a link carrying %.1f of %.1f Mbit/s planned %.1f after 5 s\n",
                carried / 1e6, static_cast<double>(planned) / 1e6, fell / 1e6);
    expect(fell <= carried, "a full link's plan falls to what it carried within five seconds");
}

/// The rate `link` plans after `seconds` of video at its plan over a link that carries `capacity`
/// and loses `share` of what is sent at any rate.
std::uint64_t planAfter(stream::LinkRate& link, std::uint64_t& now, int seconds, double capacity,
                        double share) {
    const stream::VideoCodecs hevc = stream::codecBit(stream::VideoCodec::Hevc);
    constexpr double datagramBytes = 1428;
    double sent = 0;
    double received = 0;
    for (int tick = 0; tick < seconds * 10; ++tick) {
        now += 100'000;
        const double rate = static_cast<double>(link.plan().value().bitsPerSecond);
        const double datagrams = rate / 8 / datagramBytes / 10;
        sent += datagrams;
        received += datagrams * std::min(1.0, capacity / rate) * (1 - share);
        link.report(reported(static_cast<std::uint64_t>(sent), static_cast<std::uint64_t>(received),
                             static_cast<std::uint64_t>(datagramBytes), hevc),
                    now);
    }
    return link.plan().value().bitsPerSecond;
}

void lossAtAnyRateIsNotCongestion() {
    using stream::VideoCodec;
    const stream::VideoCodecs hevc = stream::codecBit(VideoCodec::Hevc);
    stream::LinkRate link{hevc};
    drive(link, 0, 1'000'000, [&](const Probed& burst) {
        stream::wire::Report back = reported(burst.sent, burst.sent, 0, hevc);
        back.probeBurst = burst.burst;
        back.probeDatagrams = burst.sent;
        return back;
    });
    std::uint64_t now = 3'000'000;
    const std::uint64_t steady = planAfter(link, now, 60, 1e9, 0.08);
    expect(steady == stream::hardwareTop, "a link losing 8% at any rate keeps its rate");
    const std::uint64_t full = planAfter(link, now, 60, 12e6, 0.08);
    std::printf(
        "stream: 8%% lost at any rate planned %.1f Mbit/s, and %.1f once the link carried 12\n",
        static_cast<double>(steady) / 1e6, static_cast<double>(full) / 1e6);
    expect(full <= 14'000'000, "and still falls when the link fills");
}

/// A 5 Mbit/s link under HEVC with no PyroWave to probe for: once the video that filled its plan
/// lost frames, raises stay under what arrived.
void aFilledLinkBoundsRaisesWithoutProbes() {
    using stream::VideoCodec;
    const stream::VideoCodecs hevc = stream::codecBit(VideoCodec::Hevc);
    constexpr double capacity = 5e6;
    constexpr double datagramBytes = 1428;
    stream::LinkRate link{hevc};
    drive(link, 0, 1'000'000, [&](const Probed& burst) {
        const auto heard = static_cast<std::uint32_t>(burst.sent * 0.03);
        stream::wire::Report back = reported(burst.sent, heard, 0, hevc);
        back.probeBurst = burst.burst;
        back.probeDatagrams = heard;
        return back;
    });
    double sent = 0;
    double received = 0;
    bool lost = false;
    std::uint64_t highest = 0;
    for (std::uint64_t now = 2'000'000; now < 122'000'000; now += 100'000) {
        const double rate = static_cast<double>(link.plan().value().bitsPerSecond);
        const double datagrams = rate / 8 / datagramBytes / 10;
        sent += datagrams;
        received += datagrams * std::min(1.0, capacity / rate);
        lost = lost || rate > capacity;
        if (lost) {
            highest = std::max(highest, link.plan().value().bitsPerSecond);
        }
        link.report(reported(static_cast<std::uint64_t>(sent), static_cast<std::uint64_t>(received),
                             static_cast<std::uint64_t>(datagramBytes), hevc),
                    now);
    }
    std::printf("stream: HEVC alone on a 5 Mbit/s link went to %.1f Mbit/s after its first loss; "
                "%s\n",
                static_cast<double>(highest) / 1e6, link.summary().c_str());
    expect(lost, "a raise ran past the link's rate");
    expect(static_cast<double>(highest) <= capacity * 1.1,
           "and after it lost frames no raise went far past what arrived");
}

/// A 13 Mbit/s link under a hardware codec: once a probe stops there, the plan stays under it.
void aRaiseStopsWhereAProbeFoundTheLinkFull() {
    using stream::VideoCodec;
    // PyroWave on both ends, so the link is probed for it now and then.
    const stream::VideoCodecs hevc =
        stream::adding(stream::codecBit(VideoCodec::PyroWave), VideoCodec::Hevc);
    constexpr double capacity = 13e6;
    constexpr double datagramBytes = 1428;
    stream::LinkRate link{hevc};
    drive(link, 1'000'000, 1'760'000, [&](const Probed& probed) {
        const auto heard = static_cast<std::uint32_t>(probed.sent * 0.07);
        return stream::wire::Report{.decoders = hevc,
                                    .datagrams = heard,
                                    .bytes = 0,
                                    .newest = probed.sent,
                                    .probeBurst = probed.burst,
                                    .probeDatagrams = heard,
                                    .probeQueueUs = 0,
                                    .pictureWidth = 0,
                                    .pictureHeight = 0,
                                    .framesPerSecond = 0};
    });
    expect(link.plan() && static_cast<double>(link.plan()->bitsPerSecond) < capacity,
           "the opening probe plans under the link's rate");
    double sent = 0;
    double received = 0;
    double owed = 0;
    std::uint32_t burst = 0;
    std::uint32_t probeSent = 0;
    double sending = 0;
    std::uint64_t highest = 0;
    bool stopped = false;
    for (std::uint64_t now = 2'000'000; now < 62'000'000; now += 1000) {
        sending = static_cast<double>(link.plan().value().bitsPerSecond);
        if (const std::optional<stream::LinkRate::Probing> probing = link.probe(now)) {
            burst = probing->burst;
            sending = static_cast<double>(probing->bitsPerSecond);
            owed += sending / 8 / 1000 /
                    static_cast<double>(stream::probeDatagramBytes(stream::LinkWay::Lan));
            const auto count = static_cast<std::uint32_t>(owed);
            owed -= count;
            probeSent += count;
            link.probed(burst, count);
            stopped = stopped || sending > capacity;
        }
        const double datagrams = sending / 8 / datagramBytes / 1000;
        sent += datagrams;
        received += datagrams * std::min(1.0, capacity / sending);
        if (stopped) {
            highest = std::max(highest, link.plan().value().bitsPerSecond);
        }
        if (now % 20'000 == 0) {
            link.report(
                stream::wire::Report{.decoders = hevc,
                                     .datagrams = static_cast<std::uint64_t>(received),
                                     .bytes = static_cast<std::uint64_t>(received * datagramBytes),
                                     .newest = static_cast<std::uint64_t>(sent),
                                     .probeBurst = burst,
                                     .probeDatagrams = probeSent,
                                     .probeQueueUs = sending > capacity ? 5'000U : 0U,
                                     .pictureWidth = 0,
                                     .pictureHeight = 0,
                                     .framesPerSecond = 0},
                now);
        }
    }
    std::printf("stream: on a 13 Mbit/s link the plan reached %.1f Mbit/s after a probe stopped; "
                "%s\n",
                static_cast<double>(highest) / 1e6, link.summary().c_str());
    expect(stopped, "a probe ran past the link's rate");
    expect(static_cast<double>(highest) <= capacity * 0.9,
           "and the plan stays under what the link carried when the probe stopped");
}

void aGuestThatMissesPyroWaveFramesGivesItUp() {
    constexpr std::uint64_t second = 1'000'000;
    stream::GuestFit fit;
    expect(!fit.take({}, true, 0), "the first counts only start a stretch");
    expect(!fit.take({.decoded = 297, .dropped = 3, .late = 0}, true, 5 * second),
           "1% missed keeps PyroWave");
    expect(!fit.take({.decoded = 400, .dropped = 3, .late = 0}, true, 8 * second),
           "a stretch is not judged before five seconds");
    expect(!fit.take({.decoded = 300, .dropped = 3, .late = 0}, true, 10 * second + 1),
           "a stretch of no frames is not judged");
    expect(fit.take({.decoded = 552, .dropped = 27, .late = 24}, true, 15 * second + 1),
           "16% missed over five seconds gives PyroWave up");
    expect(fit.pyroWaveGivenUp() && fit.missed() > 0.15, "the share that gave it up is kept");

    stream::GuestFit slow;
    expect(!slow.take({}, true, 0), "a new stretch");
    expect(!slow.take({.decoded = 300, .arrivalUs = 20'000}, true, 5 * second),
           "PyroWave decoded 20 ms after its send keeps it");
    expect(!slow.take({.decoded = 420, .arrivalUs = 50'000}, true, 8 * second),
           "its arrival is not judged while its decoder's first frames are in the window");
    expect(slow.take({.decoded = 520, .arrivalUs = 50'000}, true, 9 * second) &&
               !slow.pyroWaveGivenUp() && slow.scale() == 0.75 && slow.arrivalUs() == 50'000,
           "PyroWave decoded 50 ms after its send asks for a smaller picture once they left");
    expect(!slow.take({.decoded = 640, .arrivalUs = 50'000}, true, 11 * second),
           "the smaller picture's frames are judged afresh");
    expect(slow.take({.decoded = 760, .arrivalUs = 40'000}, true, 13 * second) &&
               !slow.pyroWaveGivenUp() && slow.scale() == 0.5,
           "still late, a smaller one again");
    expect(slow.take({.decoded = 1000, .arrivalUs = 40'000}, true, 17 * second) &&
               slow.pyroWaveGivenUp() && slow.scale() == 1.0,
           "late at the smallest gives PyroWave up, and the hardware codec gets the whole picture");

    stream::GuestFit recovers;
    expect(!recovers.take({}, true, 0), "a new stretch");
    expect(recovers.take({.decoded = 300, .arrivalUs = 40'000}, true, 4 * second) &&
               recovers.scale() == 0.75,
           "late frames ask for a smaller picture");
    std::size_t decoded = 300;
    std::uint64_t at = 4 * second;
    bool raised = false;
    for (int window = 0; window < 3 && !raised; ++window) {
        decoded += 300;
        at += 5 * second + 1;
        raised = recovers.take({.decoded = decoded, .arrivalUs = 8'000}, true, at);
    }
    expect(raised && recovers.scale() == 1.0 && !recovers.pyroWaveGivenUp(),
           "three windows decoded on time ask for the whole picture again");
    stream::GuestFit switched;
    expect(!switched.take({}, true, 0), "a new stretch");
    expect(switched.take({.decoded = 300, .arrivalUs = 40'000}, true, 4 * second) &&
               switched.scale() == 0.75,
           "late PyroWave asks for a smaller picture");
    expect(switched.take({.decoded = 400}, false, 5 * second) && switched.scale() == 1.0,
           "and a hardware codec the host switched to gets the whole picture again");
    stream::GuestFit hardware;
    expect(!hardware.take({}, false, 0), "a new stretch");
    expect(!hardware.take({.decoded = 300, .arrivalUs = 90'000}, false, 5 * second) &&
               !hardware.pyroWaveGivenUp(),
           "a hardware codec's late frames give nothing up");
    expect(fit.framesPerSecond() == 0, "giving PyroWave up keeps the frame rate");
}

void thePlayoutDelayRidesOutStalls() {
    constexpr std::uint64_t refresh = 16'667;
    stream::PlayoutDelay delay;
    std::uint64_t now = 1'000'000;
    expect(delay.refresh(now, refresh) == 0, "no frames, no delay");
    // A steady link: every frame decoded 10 ms after its send.
    for (int frame = 0; frame < 180; ++frame) {
        now += refresh;
        delay.decoded(now - 10'000, now);
    }
    expect(delay.refresh(now, refresh) == 10'000, "a steady link waits as long as its frames take");
    // Stalls: one frame in eight comes 60 ms late, more than a tenth of the window.
    for (int frame = 0; frame < 180; ++frame) {
        now += refresh;
        delay.decoded(now - (frame % 8 == 0 || frame % 8 == 1 ? 60'000 : 10'000), now);
    }
    expect(delay.refresh(now, refresh) == 60'000,
           "frequent stalls raise the delay to their length at once");
    // The stalls end: once they leave the window the delay shrinks a millisecond a refresh.
    for (int frame = 0; frame < 190; ++frame) {
        now += refresh;
        delay.decoded(now - 10'000, now);
    }
    expect(delay.refresh(now, refresh) == 60'000 - stream::playoutShrinkUs,
           "when no stall is left in the window the delay shrinks by one step");
    std::uint64_t shrunk = 0;
    for (int frame = 0; frame < 20; ++frame) {
        now += refresh;
        delay.decoded(now - 10'000, now);
        shrunk = delay.refresh(now, refresh);
    }
    expect(shrunk == 60'000 - 21 * stream::playoutShrinkUs, "a step each refresh after");
    stream::PlayoutDelay loaded;
    for (int frame = 0; frame < 180; ++frame) {
        now += refresh;
        loaded.decoded(now - 700'000, now);
    }
    expect(loaded.refresh(now, refresh) == stream::playoutMostUs,
           "a delay past what a guest holds stops at it, to come back sooner");
    for (int frame = 0; frame < 120; ++frame) {
        now += refresh;
        delay.decoded(now - 10'000, now);
        shrunk = delay.refresh(now, refresh);
    }
    expect(shrunk == 10'000, "down to what the link needs, and no further");
    // A loop woken between refreshes asks more often, which shrinks the delay no faster.
    stream::PlayoutDelay often;
    often.decoded(now - 60'000, now);
    often.refresh(now, refresh);
    now += stream::playoutWindowUs + 1;
    const std::uint64_t before = often.refresh(now, refresh);
    for (int quarter = 0; quarter < 4; ++quarter) {
        now += refresh / 4;
        often.refresh(now, refresh);
    }
    expect(before - often.delayUs() <= stream::playoutShrinkUs &&
               before - often.delayUs() > stream::playoutShrinkUs * 9 / 10,
           "four asks within a refresh shrink it by one step together");
}

void aHostSendsTheRateAGuestAskedFor() {
    constexpr std::uint64_t capture = 16'667;
    const auto sentOf = [](std::uint8_t framesPerSecond) {
        stream::FramePace pace;
        int sent = 0;
        for (int frame = 0; frame < 600; ++frame) {
            const std::uint64_t at = 1'000'000 + static_cast<std::uint64_t>(frame) * capture;
            if (pace.due(at, framesPerSecond, 60)) {
                pace.sent(at, framesPerSecond);
                ++sent;
            }
        }
        return sent;
    };
    expect(sentOf(0) == 600, "every captured frame when the guest asks for all");
    expect(sentOf(60) == 600, "60 of 60 is every frame");
    expect(sentOf(45) == 450, "45 sends three captures in four");
    expect(sentOf(30) == 300, "30 every other");
    // The captures of a game near 60 a second, each up to 1.5 ms off its time, for two minutes.
    const auto unevenOf = [](double gameRate) {
        stream::FramePace pace;
        int uneven = 0;
        std::optional<int> last;
        for (int frame = 0; frame < 7200; ++frame) {
            const double late = static_cast<double>((frame * 7919) % 3001) - 1500.0;
            const auto at =
                static_cast<std::uint64_t>(1'000'000.0 + (frame * 1'000'000.0 / gameRate) + late);
            if (pace.due(at, 30, 60)) {
                pace.sent(at, 30);
                uneven += last && frame - *last != 2 ? 1 : 0;
                last = frame;
            }
        }
        return uneven;
    };
    for (const double rate : {60.0, 59.94, 60.1, 59.0, 58.0}) {
        expect(unevenOf(rate) == 0, "30 is every other capture of a game that is not quite at 60");
    }
}

void aStreamsRateComesFromItsCaptureTimes() {
    stream::CaptureRate rate;
    double rateNow = 0.0;
    double at = 0.0;
    // `seconds` of frames `every` microseconds apart.
    const auto frames = [&](double seconds, double every) {
        const auto count = static_cast<int>(std::ceil(seconds * 1'000'000.0 / every));
        for (int frame = 0; frame < count; ++frame) {
            rateNow = rate.take(at);
            at += every;
        }
    };
    frames(0.5, 1'000'000.0 / 60.0);
    expect(rateNow == 0.0, "half a second of frames gives no rate yet");
    frames(1.0, 1'000'000.0 / 60.0);
    expect(rateNow > 59.5 && rateNow < 60.5, "a 60 frames a second stream reads 60");
    frames(3.0, 1'000'000.0 / 40.0);
    expect(rateNow > 39.5 && rateNow < 40.5, "after two seconds at 40 it reads 40");
    expect(rate.take(at - 500'000.0) == rateNow, "a frame captured out of order is not counted");
}

void aShortfallCountsOnlyOnceItHolds() {
    using Verdict = stream::RateShortfall::Verdict;
    stream::RateShortfall gate;
    double at = 0.0;
    Verdict last = Verdict::Holds;
    // `seconds` of readings at `rate` against a least of 55, ten a second.
    const auto readings = [&](double seconds, double rate) {
        const auto count = static_cast<int>(std::ceil(seconds * 10.0));
        for (int reading = 0; reading < count; ++reading) {
            if (const Verdict verdict = gate.take(rate, 55.0, at); verdict != Verdict::Holds) {
                last = verdict;
            }
            at += 100'000.0;
        }
        const Verdict seen = last;
        last = Verdict::Holds;
        return seen;
    };
    expect(readings(1.0, 0.0) == Verdict::Holds, "an unknown rate is no shortfall");
    expect(readings(1.5, 40.0) == Verdict::Holds && readings(1.0, 60.0) == Verdict::Holds &&
               !gate.isShort(),
           "a second and a half short, as a session starts, is no shortfall");
    expect(readings(3.0, 40.0) == Verdict::FellShort && gate.isShort(),
           "two seconds short is a shortfall");
    expect(readings(5.0, 60.0) == Verdict::Holds && readings(1.0, 40.0) == Verdict::Holds,
           "five calm seconds do not end it");
    expect(readings(11.0, 60.0) == Verdict::MetAgain && !gate.isShort(),
           "ten calm seconds in a row end it");
}

void aBehindDecoderSkipsToThePresent() {
    constexpr std::uint64_t now = 10'000'000;
    const stream::LatePackets rule{40, now};
    expect(!rule.late(39, true, 0) && !rule.late(40, true, 0),
           "PyroWave keeps the newest frame and the one before it, however long they waited");
    expect(rule.late(38, true, now), "a PyroWave frame two newer ones began after is late");
    expect(!rule.late(30, false, now - stream::queuedMostUs),
           "a hardware codec's packet is decoded while it waited no longer than the most");
    expect(rule.late(30, false, now - stream::queuedMostUs - 1),
           "one queued longer is skipped, whatever its frame");
}

void fluidityKeepsEveryFrame() {
    constexpr std::uint64_t second = 1'000'000;
    stream::GuestFit fit;
    stream::GuestFit::Counts counts;
    std::uint64_t now = 0;
    const auto window = [&](std::size_t lost) {
        counts.decoded += 300 - lost;
        counts.dropped += lost;
        now += 5 * second;
        return fit.take(counts, false, now);
    };
    static_cast<void>(fit.take(counts, false, now));
    expect(window(60) && fit.framesPerSecond() == 45, "balanced, 20% lost steps down to 45");
    fit.prefer(stream::StreamPriority::Fluidity);
    expect(window(60) && fit.framesPerSecond() == 0,
           "switched to fluidity, the next window asks for every frame again");
    expect(!window(90) && fit.framesPerSecond() == 0,
           "under fluidity, losing frames never asks for fewer");
}

void qualityGivesUpFramesBeforeThePicture() {
    constexpr double fullHd = 1920.0 * 1080.0;
    constexpr double least = 0.04;
    expect(stream::qualityRate(20e6, fullHd, least, 60) == 0,
           "20 Mbit/s carries 1080p at every frame with room to spare");
    expect(stream::qualityRate(8e6, fullHd, least, 60) == 45,
           "8 Mbit/s is thin for 60 frames of 1080p, so 45 get it all");
    expect(stream::qualityRate(5.5e6, fullHd, least, 60) == 30, "5.5 Mbit/s goes to 30");
    expect(stream::qualityRate(1e6, fullHd, least, 60) == 30,
           "under that 30 is the fewest; the picture shrinks next");
}

void aGuestThatLosesFramesAsksForFewer() {
    constexpr std::uint64_t second = 1'000'000;
    stream::GuestFit fit;
    stream::GuestFit::Counts counts;
    std::uint64_t now = 0;
    // One five-second window of 300 frames on a hardware codec, `lost` of them dropped or late.
    const auto window = [&](std::size_t lost) {
        counts.decoded += 300 - lost;
        counts.dropped += lost;
        now += 5 * second;
        return fit.take(counts, false, now);
    };
    expect(!fit.take(counts, false, now), "the first counts only start a stretch");
    expect(!window(5), "a guest that loses few frames keeps every frame");
    expect(window(60) && fit.framesPerSecond() == 45, "20% lost steps down to 45");
    expect(!window(6) && fit.framesPerSecond() == 45, "a step that halved the loss is kept");
    expect(window(60) && fit.framesPerSecond() == 30, "losing a fifth again steps down to 30");
    expect(!window(9) && !window(9) && !window(9) && fit.framesPerSecond() == 30,
           "and that step helped too");
    expect(!window(0) && !window(0), "two calm windows are not enough to step up");
    expect(window(0) && fit.framesPerSecond() == 45, "the third steps back up to 45");
    expect(window(60) && fit.framesPerSecond() == 30 && fit.slowed(),
           "losing frames again takes the raise back");
    expect(!window(0) && !window(0) && !window(0) && !window(0) && !window(0),
           "a raise taken back needs twice the calm windows");
    expect(window(0) && fit.framesPerSecond() == 45, "the sixth calm window steps up");
    expect(!fit.take(counts, true, now + 10 * second), "a codec change starts a new stretch");
    // A radio away for some seconds (issue 630): the rate is back in the first window without loss,
    // every time it happens, and a link that then loses again is slow after all.
    stream::GuestFit away;
    stream::GuestFit::Counts seen;
    std::uint64_t when = 0;
    const auto after = [&](std::size_t lost) {
        seen.decoded += 300 - lost;
        seen.dropped += lost;
        when += 5 * second;
        return away.take(seen, false, when);
    };
    static_cast<void>(away.take(seen, false, when));
    for (int burst = 0; burst < 4; ++burst) {
        expect(after(69) && away.framesPerSecond() == 45 && !away.slowed(),
               "a burst asks for fewer, not yet taken for a slow link");
        expect(!after(20), "its end falls into the next window");
        expect(after(0) && away.framesPerSecond() == 0, "the first calm window asks for all again");
        for (int calm = 0; calm < 60; ++calm) {
            expect(!after(0), "and all come until the next");
        }
    }
    expect(after(69) && after(0) && after(69) && away.framesPerSecond() == 45 && away.slowed(),
           "a link that loses as soon as all are asked for again is slow");
    expect(!after(0) && away.framesPerSecond() == 45, "so it waits before it asks for more");
    // A Wi-Fi stall loses as much at a lower rate: the step is taken back and not tried again soon.
    stream::GuestFit stalled;
    stream::GuestFit::Counts stalls;
    std::uint64_t at = 0;
    const auto stall = [&]() {
        stalls.decoded += 240;
        stalls.dropped += 60;
        at += 5 * second;
        return stalled.take(stalls, false, at);
    };
    expect(!stalled.take(stalls, false, at), "a new stretch");
    expect(stall() && stalled.framesPerSecond() == 45, "a stall's loss first steps down");
    expect(stall() && stalled.framesPerSecond() == 0, "losing as much after it takes it back");
    for (int held = 0; held < stream::heldOffWindows; ++held) {
        expect(!stall() && stalled.framesPerSecond() == 0, "no step down is tried while held off");
    }
    expect(stall() && stalled.framesPerSecond() == 45, "it is tried again after the hold");
    expect(stall() && stalled.framesPerSecond() == 0, "and taken back again");
    for (int held = 0; held < 2 * stream::heldOffWindows; ++held) {
        expect(!stall(), "held off twice as long the second time");
    }
    stream::GuestFit quick;
    expect(!quick.take({}, false, 0), "a new stretch");
    expect(quick.take({.decoded = 480, .dropped = 120, .late = 0}, false, 5 * second) &&
               quick.framesPerSecond() == 60,
           "120 a second losing a fifth asks for 60");
    expect(stream::slowerRate(0, 45) == 45 && stream::slowerRate(30, 0) == 30 &&
               stream::slowerRate(45, 30) == 30 && stream::slowerRate(0, 0) == 0,
           "the slower of two rates, 0 being all");
}

/// A home line's upload with a queue that holds a second and loses nothing, as routers' do.
struct HomeLine {
    double bitsPerSecond{0};
    double queuedBits{0};
    double deliveredBits{0};
    [[nodiscard]] double queueMs() const {
        return queuedBits / bitsPerSecond * 1000;
    }
    void carry(double sentBits, double seconds) {
        queuedBits += sentBits;
        const double out = std::min(queuedBits, bitsPerSecond * seconds);
        queuedBits -= out;
        deliveredBits += out;
    }
};

/// Runs `link` over `line` from `fromUs` to `toUs`, each report reaching the host 60 ms after it
/// was made: the queue in ms at each step, sorted.
std::vector<double> playOver(stream::LinkRate& link, HomeLine& line, std::uint64_t fromUs,
                             std::uint64_t toUs) {
    const stream::VideoCodecs hevc = stream::codecBit(stream::VideoCodec::Hevc);
    const double datagramBits =
        static_cast<double>(stream::probeDatagramBytes(stream::LinkWay::Internet)) * 8;
    std::deque<std::pair<std::uint64_t, stream::wire::Report>> reports;
    std::vector<double> queues;
    double probeBits = 0;
    std::uint32_t probes = 0;
    for (std::uint64_t now = fromUs; now < toUs; now += 1000) {
        double sending = 0;
        const std::optional<stream::LinkRate::Probing> probing = link.probe(now);
        if (probing) {
            sending = static_cast<double>(probing->bitsPerSecond);
            probeBits += sending / 1000;
            const auto count = static_cast<std::uint32_t>(probeBits / datagramBits);
            probeBits -= count * datagramBits;
            probes += count;
            link.probed(probing->burst, count);
        } else if (link.plan()) {
            sending = static_cast<double>(link.plan()->bitsPerSecond);
        }
        line.carry(sending / 1000, 0.001);
        queues.push_back(line.queueMs());
        if (now % (probing ? 20'000 : 200'000) == 0) {
            const auto queueUs = static_cast<std::uint32_t>(line.queueMs() * 1000);
            const auto datagrams = static_cast<std::uint64_t>(line.deliveredBits / datagramBits);
            stream::wire::Report report =
                reported(datagrams, datagrams, static_cast<std::uint64_t>(datagramBits / 8), hevc);
            report.probeBurst = probes > 0 ? 1 : 0;
            report.probeDatagrams = probes;
            report.probeQueueUs = queueUs;
            report.queueUs = queueUs;
            reports.emplace_back(now + 60'000, report);
        }
        while (!reports.empty() && reports.front().first <= now) {
            link.report(reports.front().second, now);
            reports.pop_front();
        }
    }
    std::ranges::sort(queues);
    return queues;
}

void aHomeUploadGetsNoStandingQueue() {
    for (const double megabits : {4.0, 8.0, 20.0}) {
        stream::LinkRate link{stream::codecBit(stream::VideoCodec::Hevc),
                              stream::LinkWay::Internet};
        HomeLine line{.bitsPerSecond = megabits * 1e6};
        const std::vector<double> opening = playOver(link, line, 1'000'000, 5'000'000);
        expect(link.plan().has_value(), "the opening ramp plans a rate");
        const double before = line.deliveredBits;
        const std::vector<double> played = playOver(link, line, 5'000'000, 305'000'000);
        const double used = (line.deliveredBits - before) / 300 / line.bitsPerSecond;
        line.bitsPerSecond /= 2;
        playOver(link, line, 305'000'000, 315'000'000);
        const std::vector<double> halved = playOver(link, line, 315'000'000, 375'000'000);
        const double p99 = played[played.size() * 99 / 100];
        const double halvedP95 = halved[halved.size() * 95 / 100];
        std::printf("stream: a %.0f Mbit/s upload: opening queue at most %.0f ms, then p99 %.0f "
                    "ms, at most %.0f ms, %.0f%% used; halved, p95 %.0f ms\n",
                    megabits, opening.back(), p99, played.back(), used * 100, halvedP95);
        expect(opening.back() < 150, "the opening does not flood the line");
        expect(p99 < 60 && played.back() < 150, "the picture does not lag behind a queue");
        expect(used > 0.6, "and most of the line is used");
        expect(halvedP95 < 60, "a line that slows down gets a lower rate");
    }
}

void aHeldUpDatagramIsNoQueue() {
    stream::StandingQueue queue;
    std::uint64_t now = 0;
    const auto took = [&queue, &now](std::int64_t us) {
        queue.took(now += 200'000, us);
    };
    // The guest's clock is behind the host's by more than the way takes.
    for (const std::int64_t us : {-70'000, -69'000, -40'000, -69'500}) {
        took(us);
    }
    expect(queue.us() < 2'000, "one datagram held up is no queue");
    for (const std::int64_t us : {-30'000, -28'000, -31'000}) {
        took(us);
    }
    expect(queue.us() == 39'000, "several in a row are");
}

/// Two shells on one path of Play online's: the guest found at one address and heard from another,
/// as when its router moved it meanwhile.
void aSessionOverTheInternetFollowsItsGuest() {
    const stream::VideoCodecs hevc = stream::codecBit(stream::VideoCodec::Hevc);
    stream::UdpSocket router{0};
    const std::optional<stream::UdpAddress> found = stream::udpAddress("127.0.0.1", router.port());
    stream::HostStream host{stream::HostStream::Setup{.keys = keysFor(5),
                                                      .guest = "Friend",
                                                      .pad = {},
                                                      .motion = {},
                                                      .keyboard = {},
                                                      .mouse = {},
                                                      .mapping = {},
                                                      .encoders = hevc,
                                                      .way = stream::LinkWay::Internet,
                                                      .port = 0,
                                                      .guestAt = found}};
    std::vector<char> buffer(stream::largestDatagram);
    stream::UdpAddress from;
    expect(router.receive(buffer, from, std::chrono::milliseconds{2000}).has_value() &&
               from.port == host.port(),
           "the host sends to its guest before it is heard, which opens its router");
    const stream::GuestStream guest{
        stream::GuestStream::Setup{.host = stream::udpAddress("127.0.0.1", host.port()).value(),
                                   .keys = keysFor(5),
                                   .video = {},
                                   .audio = {},
                                   .decoders = hevc,
                                   .way = stream::LinkWay::Internet,
                                   .port = 0}};
    expect(waitFor([&host] {
               return host.joined();
           }),
           "the guest joins from where it is, not where it was found");
    expect(waitFor([&host] {
               return host.plan().has_value();
           }),
           "and the opening ramp plans a rate");
    expect(host.plan().value_or(stream::LinkPlan{}).codec == stream::VideoCodec::Hevc,
           "for a hardware codec");
}

void theLinkPicksTheCodec() {
    using stream::VideoCodec;
    const stream::VideoCodecs all = stream::adding(
        stream::adding(stream::codecBit(VideoCodec::PyroWave), VideoCodec::Hevc), VideoCodec::H264);
    // The opening probe: sent as asked, and the guest's word on it once it is over.
    const auto opening = [](stream::LinkRate& link, double share, stream::VideoCodecs decoders) {
        constexpr std::uint64_t start = 1'000'000;
        constexpr std::uint64_t end = start + 760'000;
        std::uint32_t heard = 0;
        drive(link, start, end, [&](const Probed& probed) {
            heard = static_cast<std::uint32_t>(probed.sent * share);
            return stream::wire::Report{.decoders = decoders,
                                        .datagrams = heard,
                                        .bytes = 0,
                                        .newest = probed.sent,
                                        .probeBurst = probed.burst,
                                        .probeDatagrams = heard,
                                        .probeQueueUs = 0,
                                        .pictureWidth = 0,
                                        .pictureHeight = 0,
                                        .framesPerSecond = 0};
        });
        expect(heard > 0, "the opening probe is sent");
        return end;
    };

    // The plan's codec and rate, none planned reading as H.264 at 0.
    const auto planned = [](const stream::LinkRate& link) {
        return link.plan().value_or(
            stream::LinkPlan{.codec = VideoCodec::H264, .bitsPerSecond = 0});
    };
    stream::LinkRate wired{all};
    expect(!wired.plan(), "nothing is coded before the link was probed");
    opening(wired, 1.0, all);
    expect(planned(wired).codec == VideoCodec::PyroWave &&
               planned(wired).bitsPerSecond >= stream::pyroWaveFloor,
           "a link that carries the probe whole gets PyroWave");
    const auto noPyroWave = stream::without(all, VideoCodec::PyroWave);
    wired.report(reported(1000, 1000, 1428, noPyroWave), 2'000'000);
    expect(planned(wired).codec == VideoCodec::Hevc &&
               planned(wired).bitsPerSecond <= stream::hardwareTop,
           "a guest that stops offering PyroWave gets the best hardware codec");

    stream::LinkRate wifi{all};
    opening(wifi, 0.3, all);
    expect(planned(wifi).codec == VideoCodec::Hevc && planned(wifi).bitsPerSecond > 0 &&
               planned(wifi).bitsPerSecond <= stream::hardwareTop,
           "one that carries a third of it gets the best hardware codec both ends have");

    stream::LinkRate pyroWaveOnly{stream::codecBit(VideoCodec::PyroWave)};
    opening(pyroWaveOnly, 0.3, all);
    expect(planned(pyroWaveOnly).codec == VideoCodec::PyroWave,
           "with no hardware codec on both ends PyroWave codes anyway");

    // Running: a link that drops a tenth of what is sent is over its rate.
    stream::LinkRate running{all};
    std::uint64_t now = opening(running, 1.0, all);
    const std::uint64_t first = planned(running).bitsPerSecond;
    std::uint64_t sent = 0;
    std::uint64_t received = 0;
    for (int second = 0; second < 4; ++second) {
        for (int tick = 0; tick < 10; ++tick) {
            now += 100'000;
            sent += 1000;
            received += 900;
            running.report(reported(sent, received, 1428, all), now);
        }
    }
    expect(planned(running).codec == VideoCodec::Hevc,
           "a link that loses frames at PyroWave's rate falls back to a hardware codec");
    expect(running.summary().find("switches=1") != std::string::npos, "and the switch is counted");
    const std::uint64_t hardwareRate = planned(running).bitsPerSecond;

    // A probe on the hardware codec ramps up from the plan's rate; on a 60 Mbit/s link its queue
    // grows once it passes that, and it stops there with the plan kept.
    constexpr std::uint64_t capacity = 60'000'000;
    const auto queued = [&](const Probed& probed) {
        stream::wire::Report back = reported(sent, received, 1428, all);
        back.probeBurst = probed.burst;
        back.probeDatagrams = probed.sent;
        back.probeQueueUs = probed.bitsPerSecond > capacity ? 5'000 : 0;
        return back;
    };
    now += 11'000'000;
    const std::vector<std::uint64_t> stopped = drive(running, now, now + 1'500'000, queued);
    expect(!stopped.empty() && stopped.back() >= hardwareRate * 99 / 100 &&
               stopped.back() <= hardwareRate * 101 / 100,
           "a hardware codec's link is probed again, from the plan's rate");
    expect(stopped.front() > capacity && stopped.front() < capacity * 6 / 5 &&
               planned(running).codec == VideoCodec::Hevc,
           "and a probe whose queue grows stops just past the link's rate, the plan kept");
    std::printf("stream: a probe from %.0f Mbit/s stopped at %.0f Mbit/s after %zu ms\n",
                static_cast<double>(stopped.back()) / 1e6,
                static_cast<double>(stopped.front()) / 1e6, stopped.size());

    // The next, twice as far off, on a link with room: it reaches PyroWave's rate and PyroWave
    // codes again.
    now += 21'000'000;
    const auto whole = [&](const Probed& probed) {
        stream::wire::Report back = reported(sent, received, 1428, all);
        back.probeBurst = probed.burst;
        back.probeDatagrams = probed.sent;
        return back;
    };
    const std::vector<std::uint64_t> passed = drive(running, now, now + 2'500'000, whole);
    expect(!passed.empty() && passed.front() > stream::pyroWaveFloor &&
               planned(running).codec == VideoCodec::PyroWave,
           "and once a probe reaches PyroWave's rate with the queue still short PyroWave codes "
           "again");
    std::printf("stream: link %s, first %.0f Mbit/s\n", running.summary().c_str(),
                static_cast<double>(first) / 1e6);

    stream::LinkRate refused{all};
    opening(refused, 0.3, all);
    refused.refuse(VideoCodec::Hevc);
    expect(planned(refused).codec == VideoCodec::H264 && planned(refused).bitsPerSecond > 0,
           "a codec that cannot open gives way to the next");
}

/// A capped link carries its rate, holds what comes faster in a 20 ms queue and drops what that
/// has no room for.
void theCapQueuesAndDropsWhatTheRateHasNoRoomFor() {
    stream::LinkCap cap;
    const std::string datagram(1428, 'x');
    expect(cap.push(datagram, 1) && cap.pop(1).has_value(),
           "with no cap everything goes through at once");
    constexpr std::uint64_t rate = 8'000'000;
    cap.set(rate);
    std::uint64_t carried = 0;
    std::uint64_t longestUs = 0;
    std::deque<std::uint64_t> queuedAt;
    // Twice the rate offered for a second.
    for (std::uint64_t now = 1; now <= 1'000'000; now += 714) {
        if (cap.push(datagram, now)) {
            queuedAt.push_back(now);
        }
        while (const std::optional<stream::LinkCap::Out> out = cap.pop(now)) {
            carried += out->datagram.size() * 8;
            longestUs = std::max(longestUs, out->leftUs - queuedAt.front());
            queuedAt.pop_front();
        }
    }
    std::printf("stream: an 8 Mbit/s cap carried %.2f Mbit in a second, queued up to %.1f ms\n",
                static_cast<double>(carried) / 1e6, static_cast<double>(longestUs) / 1000);
    expect(static_cast<double>(carried) > rate * 0.93 && static_cast<double>(carried) < rate * 1.05,
           "a cap carries its rate and no more");
    expect(longestUs > 15'000 && longestUs <= 21'000, "and what waits, waits its 20 ms queue");
    cap.set(0);
    std::optional<stream::LinkCap::Out> last;
    expect(cap.push(datagram, 3'000'000), "lifting it takes everything");
    while (std::optional<stream::LinkCap::Out> out = cap.pop(3'000'000)) {
        last = std::move(out);
    }
    expect(last && last->leftUs == 3'000'000, "and lets it through at once");
}

/// A 440 Hz tone through Opus, one packet lost on the way: the guest plays every frame, the lost
/// one filled in, and the tone comes out.
void soundSurvivesTheCodec() {
    stream::AudioEncoder encoder;
    constexpr std::size_t frames = 50;
    constexpr double pitch = 440.0;
    constexpr double level = 0.5;
    std::vector<std::string> packets;
    std::vector<float> frame(stream::audioFrame * stream::audioChannels);
    for (std::size_t n = 0; n < frames; ++n) {
        for (std::size_t i = 0; i < stream::audioFrame; ++i) {
            const double t = static_cast<double>(n * stream::audioFrame + i) / stream::audioRate;
            const auto sample =
                static_cast<float>(level * std::sin(2 * std::numbers::pi * pitch * t));
            frame[2 * i] = sample;
            frame[2 * i + 1] = sample;
        }
        packets.push_back(encoder.encode(frame));
    }

    std::size_t played = 0;
    double energy = 0.0;
    stream::GuestAudio guest{[&](std::span<const float> samples) {
        expect(samples.size() == stream::audioFrame * stream::audioChannels,
               "each frame plays whole");
        ++played;
        for (const float sample : samples) {
            energy += static_cast<double>(sample) * sample;
        }
    }};
    for (std::size_t n = 0; n < frames; ++n) {
        if (n == frames / 2) {
            continue;
        }
        guest.take(stream::wire::AudioPacket{.sequence = static_cast<std::uint32_t>(n + 1),
                                             .capturedUs = 1000,
                                             .data = packets[n]},
                   1500, 0);
    }
    expect(played == frames, "a lost packet is filled in");
    const double rms = std::sqrt(energy / static_cast<double>(frames * frame.size()));
    std::printf("stream: sound rms %.3f, %s\n", rms, guest.summary().c_str());
    expect(rms > 0.25 && rms < 0.45, "the tone comes out at its level");
    expect(guest.summary().starts_with("packets=49 lost=1 arrival=0.50/0.50"),
           "the guest counts what came, what was lost and how long it took");
}

/// A bucket full to its depth lets that much through at once, then its rate: what the host's
/// pacer holds a frame's tail back by.
void theBucketHoldsBackWhatItsRateHasNoRoomFor() {
    stream::TokenBucket bucket;
    bucket.set(1'000'000, 10'000);
    expect(bucket.take(10'000, 5), "a full bucket lets its depth through at once");
    expect(!bucket.take(1'000, 5), "and nothing more then");
    expect(bucket.waitUs(1'000, 5) == 1'000, "a kilobyte more waits a millisecond at 1 MB/s");
    expect(bucket.take(1'000, 1'005), "and goes once it has");
    expect(!bucket.take(20'000, 10'000'000), "it never holds more than its depth");
}

void thisSystemReachesWhatItBuilds() {
    expect(stream::playingMissing().empty(), "every platform plays a host's game");
#ifdef __linux__
    expect(stream::hostingMissing().empty(), "Linux hosts");
#else
    expect(!stream::hostingMissing().empty(), "and only Linux has a screen to stream");
#endif
}

void theMeterReadsEachSecond() {
    stream::StreamMeter meter;
    expect(!meter.take({.shown = 100, .lost = 2}, 1'000'000), "the first counts only start it");
    expect(!meter.take({.shown = 130, .lost = 2}, 1'500'000), "nothing before a second passed");
    const std::optional<stream::StreamReading> calm = meter.take({.shown = 160,
                                                                  .lost = 2,
                                                                  .latencyMs = 17.6,
                                                                  .roundTripUs = 2'400,
                                                                  .bytesPerSecond = 3'000'000},
                                                                 2'000'000);
    expect(calm && calm->framesPerSecond == 60 && calm->lostPerSecond == 0 &&
               calm->latencyMs == 18 && calm->roundTripMs == 2 && calm->tenthsOfMegabits == 240 &&
               calm->quality == stream::StreamQuality::Good,
           "a second's frames, latency, round trip and bitrate, graded Good");
    const std::optional<stream::StreamReading> lossy =
        meter.take({.shown = 214, .lost = 8, .latencyMs = 30, .roundTripUs = 5'000}, 3'000'000);
    expect(lossy && lossy->framesPerSecond == 54 && lossy->lostPerSecond == 6 &&
               lossy->quality == stream::StreamQuality::Poor,
           "a tenth of the frames lost reads Poor");
    expect(stream::qualityOf({.latencyMs = 70, .framesPerSecond = 60}) ==
                   stream::StreamQuality::Fair &&
               stream::qualityOf({.latencyMs = 20, .roundTripMs = 80, .framesPerSecond = 60}) ==
                   stream::StreamQuality::Poor,
           "a slow picture reads Fair, a slow link Poor");
}

/// A stage link that records what it is asked, its hand-over kept for the test to give frames to.
class FakeStageLink final : public stream::StageLink {
  public:
    struct Record {
        int opened{0};
        int closed{0};
        std::vector<stream::PictureSize> asks;
        stream::StageLink::Hand hand;
    };

    explicit FakeStageLink(Record& record) : record_{record} {
    }
    ~FakeStageLink() override {
        ++record_.closed;
    }
    FakeStageLink(const FakeStageLink&) = delete;
    FakeStageLink& operator=(const FakeStageLink&) = delete;
    FakeStageLink(FakeStageLink&&) = delete;
    FakeStageLink& operator=(FakeStageLink&&) = delete;

    void ask(stream::PictureSize size) override {
        record_.asks.push_back(size);
    }

  private:
    Record& record_;
};

/// Opens fake links that write to `record`.
stream::StageCapture::Opener opensInto(FakeStageLink::Record& record) {
    return [&record](const display::GameDisplay& /*stage*/, stream::StageLink::Hand hand) {
        ++record.opened;
        record.hand = std::move(hand);
        return std::make_unique<FakeStageLink>(record);
    };
}

/// A 4x2 frame whose buffer sets `returned` once let go.
stream::StageFrame stageFrame(bool& returned) {
    return stream::StageFrame{
        .picture = gpu2d::ImportedYcbcr{.luma = {},
                                        .chroma = {},
                                        .width = 4,
                                        .height = 2,
                                        .owner = std::shared_ptr<bool>{&returned,
                                                                       [](bool* flag) {
                                                                           *flag = true;
                                                                       }}},
        .capturedUs = 7};
}

void theStageHasOneLinkForEveryone() {
    FakeStageLink::Record record;
    stream::StageCapture stage{opensInto(record), display::GameDisplaySource{}};
    std::vector<std::string> order;
    std::vector<std::shared_ptr<const void>> held;
    {
        const stream::StageCapture::Subscription picture = stage.subscribe(
            {.coded = {}, .picture = [&](gpu2d::ImportedYcbcr frame, std::uint64_t capturedUs) {
                 order.emplace_back(capturedUs == 7 ? "picture" : "picture late");
                 held.push_back(std::move(frame.owner));
             }});
        {
            stream::StageCapture::Subscription coded = stage.subscribe(
                {.coded =
                     [&](const gpu2d::ImportedYcbcr& /*frame*/, std::uint64_t capturedUs) {
                         order.emplace_back(capturedUs == 7 ? "coded" : "coded late");
                     },
                 .picture = {}});
            expect(record.opened == 1, "two subscribers share one link to the stage");

            bool returned = false;
            record.hand(stageFrame(returned));
            expect(order == std::vector<std::string>{"picture", "coded"},
                   "each frame reaches every subscriber, the picture first");
            expect(!returned, "a frame the picture keeps stays Gamescope's to give back");
            held.clear();
            expect(returned, "a frame goes back once every subscriber let go");

            coded.fit({.width = 1920, .height = 1164});
            coded.fit({.width = 1920, .height = 1164});
            expect(record.opened == 1 && record.asks.size() == 1 &&
                       record.asks.back() == stream::PictureSize{.width = 1920, .height = 1164},
                   "a size ask renegotiates the one link in place, once");
        }
        expect(record.asks.size() == 2 && record.asks.back() == stream::PictureSize{} &&
                   record.closed == 0,
               "the asker leaving gives the screen's own size back, the link kept");
    }
    expect(record.closed == 1, "the last subscriber leaving closes the link");
    {
        const stream::StageCapture::Subscription again = stage.subscribe(
            {.coded =
                 [](const gpu2d::ImportedYcbcr& /*frame*/, std::uint64_t /*capturedUs*/) {
                 },
             .picture = {}});
        expect(record.opened == 2, "a subscriber after that opens it again");
    }
}

void aStageThatCameBackIsLinkedAgain() {
    FakeStageLink::Record record;
    std::optional<display::GameDisplay> up{std::in_place};
    up->run = 1;
    stream::StageCapture stage{opensInto(record), display::GameDisplaySource{[&up] {
                                   return up;
                               }}};
    int frames = 0;
    {
        const stream::StageCapture::Subscription picture = stage.subscribe(
            {.coded = {},
             .picture = [&](const gpu2d::ImportedYcbcr& /*frame*/, std::uint64_t /*capturedUs*/) {
                 ++frames;
             }});
        stream::StageCapture::Subscription sized = stage.subscribe(
            {.coded =
                 [](const gpu2d::ImportedYcbcr& /*frame*/, std::uint64_t /*capturedUs*/) {
                 },
             .picture = {}});
        sized.fit({.width = 1280, .height = 800});
        stage.service();
        expect(record.opened == 1 && record.closed == 0, "a stage that stays up keeps its link");

        up.reset();
        stage.service();
        stage.service();
        expect(record.opened == 1 && record.closed == 1,
               "the link to a stage that ended closes, and none is tried while it is away");
        sized.fit({.width = 1920, .height = 1200});

        up.emplace();
        up->run = 2;
        stage.service();
        stage.service();
        expect(record.opened == 2 && record.closed == 1, "a stage that came back is linked once");
        expect(record.asks.back() == stream::PictureSize{.width = 1920, .height = 1200},
               "at the size asked meanwhile");
        bool returned = false;
        record.hand(stageFrame(returned));
        expect(frames == 1, "its frames reach who was subscribed before");
    }
    expect(record.closed == 2, "the last subscriber leaving closes the link");
    stage.service();
    expect(record.opened == 2, "nobody subscribed, nothing is opened");
}

#ifdef __linux__
/// The coder this thread started last (`stream::openCoderProcess`).
pid_t coderProcess() {
    std::ifstream children{"/proc/thread-self/children"};
    pid_t last = -1;
    for (pid_t child = -1; children >> child;) {
        last = child;
    }
    return last;
}

/// A guest over loopback of a host that codes HEVC and H.264 in turn, and the stage it shows: a
/// driver that ends its process, as radeonsi does when the encoder hangs, costs the stream that
/// codec and no more, and a coder that is late costs the frames it was late for.
void aCoderThatDiesCostsTheStreamItsCodec() {
    using stream::VideoCodec;
    const stream::VideoCodecs both =
        stream::adding(stream::codecBit(VideoCodec::Hevc), VideoCodec::H264);
    if ((stream::encodableHere() & both) != both) {
        std::printf("stream: HEVC and H.264 are not both coded here\n");
        return;
    }
    stream::HostStream host{stream::HostStream::Setup{.keys = keysFor(6),
                                                      .guest = "Guest",
                                                      .pad = {},
                                                      .motion = {},
                                                      .keyboard = {},
                                                      .mouse = {},
                                                      .mapping = {},
                                                      .encoders = both}};
    std::mutex cameMutex;
    std::vector<stream::wire::VideoPacket> came;
    const stream::GuestStream guest{stream::GuestStream::Setup{
        .host = stream::udpAddress("127.0.0.1", host.port()).value(),
        .keys = keysFor(6),
        .video =
            [&](const stream::wire::VideoPacket& packet, std::uint64_t /*receivedUs*/,
                std::int64_t /*hostAheadUs*/) {
                const std::lock_guard lock{cameMutex};
                came.push_back(packet);
                return false;
            },
        .audio = {},
        .decoders = both}};
    FakeStageLink::Record record;
    stream::StageCapture stage{opensInto(record), display::GameDisplaySource{}};
    stream::Audience audience;
    audience.add(host);
    {
        const stream::HostVideo video{audience, stage};
        expect(waitFor([&host] {
                   return host.plan().has_value();
               }),
               "the guest joins and its link is measured");
        const Nv12 source = testPicture(640, 384);
        const gpu2d::ImportedYcbcr picture = stream::gpuPicture(captured(source));
        // The stage shows frames until the guest hears one of `codec`, or none for ten seconds.
        const auto heard = [&](VideoCodec codec) {
            {
                const std::lock_guard lock{cameMutex};
                came.clear();
            }
            std::optional<stream::wire::VideoPacket> first;
            static_cast<void>(waitFor([&] {
                record.hand(stream::StageFrame{.picture = picture,
                                               .capturedUs = stream::wire::nowMicros()});
                const std::lock_guard lock{cameMutex};
                const auto found = std::ranges::find(came, static_cast<std::uint8_t>(codec),
                                                     &stream::wire::VideoPacket::codec);
                if (found != came.end()) {
                    first = *found;
                }
                return first.has_value();
            }));
            return first;
        };
        expect(heard(VideoCodec::Hevc).has_value(), "the stream begins on HEVC");

        const pid_t late = coderProcess();
        expect(late > 0 && late != ::getpid(), "a hardware codec codes in a process of its own");
        ::kill(late, SIGSTOP);
        const auto stopped = std::chrono::steady_clock::now();
        for (int frame = 0; frame < 30; ++frame) {
            record.hand(
                stream::StageFrame{.picture = picture, .capturedUs = stream::wire::nowMicros()});
        }
        expect(std::chrono::steady_clock::now() - stopped < std::chrono::seconds{1},
               "a coder that hangs does not hold up the shell frame after frame");
        std::this_thread::sleep_for(std::chrono::milliseconds{100});
        ::kill(late, SIGCONT);
        const std::optional<stream::wire::VideoPacket> resumed = heard(VideoCodec::Hevc);
        expect(resumed && resumed->key, "and once it goes on, so does the stream, on a key frame");

        ::kill(coderProcess(), SIGABRT);
        const std::optional<stream::wire::VideoPacket> after = heard(VideoCodec::H264);
        expect(after && after->key, "a coder that dies leaves the stream to go on in H.264");
        expect(!host.over(), "with the guest still there");
    }
    audience.remove(host);
}
#endif

} // namespace

int main(int argc, char** argv) try {
    if (argc == 3 && argv[1] == stream::videoCoderCommand) {
        return stream::runVideoCoder(argv[2]);
    }
    if (argc == 4 && std::string_view{argv[1]} == "--write-coded-picture") {
        writeCodedPicture(argv[2], argv[3]);
        return 0;
    }
    theStageHasOneLinkForEveryone();
    aStageThatCameBackIsLinkedAgain();
    datagramsOpenOnce();
    payloadsReadAsWritten();
    rumbleSurvivesLostDatagrams();
    aSessionCarriesInputAndEnds();
    withdrawingKeepsTheLastCodec();
    noCommonCodecEndsTheSession();
    lostPacketsComeBackFromParity();
    aCalmPictureKeepsItsRateAfterALoss();
    aRaiseStopsWhereAProbeFoundTheLinkFull();
    aFullLinkFallsToWhatArrives();
    lossAtAnyRateIsNotCongestion();
    aFilledLinkBoundsRaisesWithoutProbes();
    theHostsEndReachesTheGuest();
    anEndBeforeTheGuestCameIsToldAsItComes();
    aPictureHoldsEveryPixelOfTheGame();
    aPictureKeepsItsColoursInEveryCoding();
    // A tree built without PyroWave (`--pyrowave off`) codes with the hardware codecs alone.
    if (stream::holds(stream::decodableHere(), stream::VideoCodec::PyroWave)) {
        aPictureCodedElsewhereDecodes();
    } else {
        std::printf("stream: PyroWave is not built here\n");
    }
#ifndef __APPLE__
    if (stream::holds(stream::encodableHere(), stream::VideoCodec::PyroWave)) {
        picturesSurviveTheCodec();
    }
#endif
    picturesSurviveTheHardwareCodecs();
#ifdef __linux__
    aCoderThatDiesCostsTheStreamItsCodec();
#endif
    aGuestThatMissesPyroWaveFramesGivesItUp();
    aStreamsRateComesFromItsCaptureTimes();
    aShortfallCountsOnlyOnceItHolds();
    aBehindDecoderSkipsToThePresent();
    aGuestThatLosesFramesAsksForFewer();
    fluidityKeepsEveryFrame();
    qualityGivesUpFramesBeforeThePicture();
    aHostSendsTheRateAGuestAskedFor();
    thePlayoutDelayRidesOutStalls();
    theLinkPicksTheCodec();
    aHeldUpDatagramIsNoQueue();
    aHomeUploadGetsNoStandingQueue();
    aSessionOverTheInternetFollowsItsGuest();
    theCapQueuesAndDropsWhatTheRateHasNoRoomFor();
    theBucketHoldsBackWhatItsRateHasNoRoomFor();
    thisSystemReachesWhatItBuilds();
    soundSurvivesTheCodec();
    theMeterReadsEachSecond();
    std::printf("stream: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
