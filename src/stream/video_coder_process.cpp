#include "video_coder.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <variant>

#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include "codec_backends.hpp"
#include "launch/argv.hpp"
#include "launch/child_environment.hpp"
#include "launch/child_pipe.hpp"
#include "launch/descriptor.hpp"
#include "lucent/log.h"

namespace opensu::stream {
namespace {

using Clock = std::chrono::steady_clock;
using launch::Descriptor;

/// How long a new coder's first picture is waited for: it loads the driver and opens the codec.
constexpr auto firstWait = std::chrono::milliseconds{2000};
/// How long a later one is, before the capture goes on without it.
constexpr auto frameWait = std::chrono::milliseconds{250};
/// A coder this long on one picture is given up. The kernel resets a hung encoder within 10 s, and
/// the driver then ends the coder itself.
constexpr auto silentFor = std::chrono::seconds{15};
/// How long a coder whose socket closed has to end before it is killed.
constexpr auto endWait = std::chrono::milliseconds{500};

/// One picture to code, its planes' two descriptors sent beside it. Both ends are the same program,
/// so the structures go over the socket as they lie.
struct Request {
    struct Plane {
        std::uint64_t offset{0};
        std::uint64_t pitch{0};
        std::uint64_t modifier{0};
    };
    std::array<Plane, 2> planes{};
    std::uint64_t bitsPerSecond{0};
    std::int32_t width{0};
    std::int32_t height{0};
    LinkWay way{LinkWay::Lan};
    /// Both planes lie in one DMA-BUF, which the driver is told: the second descriptor is a copy.
    bool oneBuffer{false};
    bool key{false};
};

/// What a picture came to, followed by `bytes`: `packets` packets, each its length in four bytes
/// and then itself, or why it failed.
struct Reply {
    std::uint32_t bytes{0};
    std::uint32_t packets{0};
    bool coded{false};
    bool key{false};
};

constexpr std::size_t planeBytes = 2 * sizeof(int);

bool sendAll(int socket, std::string_view bytes) {
    while (!bytes.empty()) {
        const ssize_t sent = ::send(socket, bytes.data(), bytes.size(), MSG_NOSIGNAL);
        if (sent < 0 && errno == EINTR) {
            continue;
        }
        if (sent <= 0) {
            return false;
        }
        bytes.remove_prefix(static_cast<std::size_t>(sent));
    }
    return true;
}

bool receiveAll(int socket, std::span<char> into) {
    while (!into.empty()) {
        const ssize_t got = ::recv(socket, into.data(), into.size(), 0);
        if (got < 0 && errno == EINTR) {
            continue;
        }
        if (got <= 0) {
            return false;
        }
        into = into.subspan(static_cast<std::size_t>(got));
    }
    return true;
}

template <typename Message> std::string_view bytesOf(const Message& message) {
    return {reinterpret_cast<const char*>(&message), sizeof(message)};
}

/// A `Request` as one message with room for its planes' descriptors.
class RequestMessage {
  public:
    explicit RequestMessage(Request& request) : part_{&request, sizeof(request)} {
        header_.msg_iov = &part_;
        header_.msg_iovlen = 1;
        header_.msg_control = control_.data();
        header_.msg_controllen = control_.size();
    }
    ~RequestMessage() = default;
    RequestMessage(const RequestMessage&) = delete;
    RequestMessage& operator=(const RequestMessage&) = delete;
    RequestMessage(RequestMessage&&) = delete;
    RequestMessage& operator=(RequestMessage&&) = delete;

    bool send(int socket, const std::array<int, 2>& planes) {
        cmsghdr* attached = CMSG_FIRSTHDR(&header_);
        attached->cmsg_level = SOL_SOCKET;
        attached->cmsg_type = SCM_RIGHTS;
        attached->cmsg_len = CMSG_LEN(planeBytes);
        std::memcpy(CMSG_DATA(attached), planes.data(), planeBytes);
        ssize_t sent = -1;
        do {
            sent = ::sendmsg(socket, &header_, MSG_NOSIGNAL);
        } while (sent < 0 && errno == EINTR);
        return sent == static_cast<ssize_t>(part_.iov_len);
    }

    /// Waits for one; nothing once the other end closed.
    std::optional<std::array<int, 2>> receive(int socket) {
        ssize_t got = -1;
        do {
            got = ::recvmsg(socket, &header_, MSG_CMSG_CLOEXEC | MSG_WAITALL);
        } while (got < 0 && errno == EINTR);
        if (got != static_cast<ssize_t>(part_.iov_len)) {
            return std::nullopt;
        }
        const cmsghdr* attached = CMSG_FIRSTHDR(&header_);
        if (attached == nullptr || attached->cmsg_type != SCM_RIGHTS ||
            attached->cmsg_len != CMSG_LEN(planeBytes)) {
            return std::nullopt;
        }
        std::array<int, 2> planes{};
        std::memcpy(planes.data(), CMSG_DATA(attached), planeBytes);
        return planes;
    }

  private:
    iovec part_;
    alignas(cmsghdr) std::array<char, CMSG_SPACE(planeBytes)> control_{};
    msghdr header_{};
};

/// `coded`'s packets as they follow a `Reply`.
std::string packed(const CodedFrame& coded) {
    std::string body;
    for (const std::string& packet : coded.packets) {
        const auto length = static_cast<std::uint32_t>(packet.size());
        body.append(bytesOf(length));
        body.append(packet);
    }
    return body;
}

CodedFrame unpacked(const Reply& reply, std::string_view body) {
    CodedFrame coded{.packets = {}, .key = reply.key};
    coded.packets.reserve(reply.packets);
    for (std::uint32_t at = 0; at < reply.packets; ++at) {
        std::uint32_t length = 0;
        if (body.size() < sizeof(length)) {
            throw std::runtime_error{"the video coder's answer is cut short"};
        }
        std::memcpy(&length, body.data(), sizeof(length));
        body.remove_prefix(sizeof(length));
        if (body.size() < length) {
            throw std::runtime_error{"the video coder's answer is cut short"};
        }
        coded.packets.emplace_back(body.substr(0, length));
        body.remove_prefix(length);
    }
    return coded;
}

/// The coder's own lines and its driver's, told in this process's log until the coder ends.
void tellLines(int from) {
    std::string pending;
    std::array<char, 1024> chunk{};
    for (;;) {
        const ssize_t got = ::read(from, chunk.data(), chunk.size());
        if (got < 0 && errno == EINTR) {
            continue;
        }
        if (got <= 0) {
            return;
        }
        pending.append(chunk.data(), static_cast<std::size_t>(got));
        for (std::size_t end = pending.find('\n'); end != std::string::npos;
             end = pending.find('\n')) {
            lucent::info("video", "coder: {}", std::string_view{pending}.substr(0, end));
            pending.erase(0, end + 1);
        }
    }
}

class CoderProcess final : public VideoEncoder {
  public:
    explicit CoderProcess(VideoCodec codec) : CoderProcess{codec, openEnds()} {
    }
    ~CoderProcess() override {
        socket_.close();
        end();
    }
    CoderProcess(const CoderProcess&) = delete;
    CoderProcess& operator=(const CoderProcess&) = delete;
    CoderProcess(CoderProcess&&) = delete;
    CoderProcess& operator=(CoderProcess&&) = delete;

    [[nodiscard]] bool takesPictures() const noexcept override {
        return true;
    }

    CodedFrame encodePicture(const gpu2d::ImportedYcbcr& picture, std::uint64_t bitsPerSecond,
                             bool key) override {
        keyOwed_ = keyOwed_ || key;
        if (coding_) {
            if (!answered(std::chrono::milliseconds::zero())) {
                return {};
            }
            // Too late to send, and the frames after it build on it.
            static_cast<void>(take());
            keyOwed_ = true;
        }
        const auto& luma = std::get<gpu2d::DmabufPlane>(picture.luma);
        const auto& chroma = std::get<gpu2d::DmabufPlane>(picture.chroma);
        const auto plane = [](const gpu2d::DmabufPlane& from) {
            return Request::Plane{
                .offset = from.offset, .pitch = from.pitch, .modifier = from.modifier};
        };
        Request request{.planes = {plane(luma), plane(chroma)},
                        .bitsPerSecond = bitsPerSecond,
                        .width = picture.width,
                        .height = picture.height,
                        .way = way(),
                        .oneBuffer = luma.fd == chroma.fd,
                        .key = keyOwed_};
        if (!RequestMessage{request}.send(socket_.get(), {luma.fd, chroma.fd})) {
            throw std::runtime_error{"the video coder ended"};
        }
        coding_ = picture.owner;
        sentAt_ = Clock::now();
        if (!answered(everAnswered_ ? frameWait : firstWait)) {
            lucent::warn("video", "the {} coder is late; going on without its picture",
                         nameOf(codec_));
            return {};
        }
        CodedFrame coded = take();
        keyOwed_ = false;
        return coded;
    }

  private:
    /// The socket's two ends and the pipe the coder's lines come through.
    struct Ends {
        std::array<int, 2> socket{-1, -1};
        std::array<int, 2> lines{-1, -1};
    };

    static Ends openEnds() {
        Ends ends;
        if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends.socket.data()) != 0) {
            throw std::system_error{errno, std::generic_category(), "a socket for the video coder"};
        }
        if (!launch::openChildPipe(ends.lines)) {
            const int error = errno;
            ::close(ends.socket[0]);
            ::close(ends.socket[1]);
            throw std::system_error{error, std::generic_category(), "a pipe for the video coder"};
        }
        return ends;
    }

    CoderProcess(VideoCodec codec, Ends ends)
        : codec_{codec}, socket_{ends.socket[0]}, lines_{ends.lines[0]} {
        const Descriptor theirSocket{ends.socket[1]};
        const Descriptor theirLines{ends.lines[1]};
        launch::Argv argv{"opensu", {std::string{videoCoderCommand}, std::string{nameOf(codec)}}};
        launch::ChildEnvironment environment;
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, theirSocket.get(), STDIN_FILENO);
        posix_spawn_file_actions_adddup2(&actions, theirLines.get(), STDOUT_FILENO);
        posix_spawn_file_actions_adddup2(&actions, theirLines.get(), STDERR_FILENO);
        const int failed = posix_spawn(&pid_, "/proc/self/exe", &actions, nullptr, argv.data(),
                                       environment.data());
        posix_spawn_file_actions_destroy(&actions);
        if (failed != 0) {
            throw std::system_error{failed, std::generic_category(), "start the video coder"};
        }
        teller_ = std::jthread{[from = lines_.get()] {
            tellLines(from);
        }};
    }

    /// Whether the coder answers, or ended, within `wait`; throws once it was silent too long.
    [[nodiscard]] bool answered(std::chrono::milliseconds wait) const {
        const Clock::time_point until = Clock::now() + wait;
        int ready = 0;
        do {
            const auto left = std::chrono::ceil<std::chrono::milliseconds>(until - Clock::now());
            pollfd watch{.fd = socket_.get(), .events = POLLIN, .revents = 0};
            ready = ::poll(&watch, 1, std::max(static_cast<int>(left.count()), 0));
        } while (ready < 0 && errno == EINTR);
        if (ready <= 0 && Clock::now() - sentAt_ > silentFor) {
            throw std::runtime_error{"the video coder stopped answering"};
        }
        return ready > 0;
    }

    /// The answer to the picture being coded.
    CodedFrame take() {
        coding_.reset();
        Reply reply;
        std::string body;
        bool whole =
            receiveAll(socket_.get(), std::span{reinterpret_cast<char*>(&reply), sizeof(reply)});
        if (whole) {
            body.resize(reply.bytes);
            whole = receiveAll(socket_.get(), body);
        }
        if (!whole) {
            throw std::runtime_error{"the video coder ended"};
        }
        if (!reply.coded) {
            throw std::runtime_error{body};
        }
        everAnswered_ = true;
        return unpacked(reply, body);
    }

    /// Reaps the coder, killed when it runs on.
    void end() const {
        const Clock::time_point until = Clock::now() + endWait;
        int status = 0;
        while (::waitpid(pid_, &status, WNOHANG) == 0) {
            if (Clock::now() >= until) {
                lucent::warn("video", "the {} coder does not end; killing it", nameOf(codec_));
                ::kill(pid_, SIGKILL);
                while (::waitpid(pid_, &status, 0) < 0 && errno == EINTR) {
                }
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds{5});
        }
        if (WIFSIGNALED(status)) {
            lucent::warn("video", "the {} coder ended by signal {}", nameOf(codec_),
                         WTERMSIG(status));
        }
    }

    VideoCodec codec_;
    Descriptor socket_;
    Descriptor lines_;
    pid_t pid_{-1};
    /// What keeps the picture the coder reads, until it answers, and when it was handed over.
    std::optional<std::shared_ptr<const void>> coding_;
    Clock::time_point sentAt_;
    bool everAnswered_{false};
    /// The next picture coded has to be a key frame.
    bool keyOwed_{false};
    /// Ends with the coder, whose end of the pipe closes.
    std::jthread teller_;
};

std::optional<VideoCodec> hardwareCodecNamed(std::string_view name) {
    for (const VideoCodec codec : hardwareCodecs) {
        if (nameOf(codec) == name) {
            return codec;
        }
    }
    return std::nullopt;
}

/// `request`'s picture coded and what follows the reply, or why not; opens `encoder` first when
/// there is none.
std::pair<Reply, std::string> answerTo(const Request& request, const std::array<int, 2>& files,
                                       VideoCodec codec, std::unique_ptr<VideoEncoder>& encoder) {
    const Descriptor luma{files[0]};
    const Descriptor chroma{files[1]};
    Reply reply;
    std::string body;
    try {
        if (!encoder) {
            encoder = backend::openHardwareEncoder(codec);
        }
        const auto plane = [](const Request::Plane& from, int fd) {
            return gpu2d::DmabufPlane{
                .fd = fd, .offset = from.offset, .pitch = from.pitch, .modifier = from.modifier};
        };
        encoder->packetsFor(request.way);
        const CodedFrame coded = encoder->encodePicture(
            gpu2d::ImportedYcbcr{
                .luma = plane(request.planes[0], luma.get()),
                .chroma = plane(request.planes[1], request.oneBuffer ? luma.get() : chroma.get()),
                .width = request.width,
                .height = request.height,
                .owner = nullptr},
            request.bitsPerSecond, request.key);
        reply.coded = true;
        reply.key = coded.key;
        reply.packets = static_cast<std::uint32_t>(coded.packets.size());
        body = packed(coded);
    } catch (const std::runtime_error& failure) {
        body = failure.what();
    }
    reply.bytes = static_cast<std::uint32_t>(body.size());
    return {reply, std::move(body)};
}

} // namespace

std::unique_ptr<VideoEncoder> openCoderProcess(VideoCodec codec) {
    return std::make_unique<CoderProcess>(codec);
}

int runVideoCoder(std::string_view codec) {
    const std::optional<VideoCodec> named = hardwareCodecNamed(codec);
    if (!named) {
        lucent::error("video", "no hardware codec is called {}", codec);
        return 1;
    }
    // The other end learns of a crash as the socket closes, which a core dump would hold up. One
    // byte, not zero: Linux pipes a core to its handler even at zero.
    const rlimit noCore{1, 1};
    static_cast<void>(::setrlimit(RLIMIT_CORE, &noCore));
    std::unique_ptr<VideoEncoder> encoder;
    for (;;) {
        Request request;
        const auto files = RequestMessage{request}.receive(STDIN_FILENO);
        if (!files) {
            return 0;
        }
        const auto [reply, body] = answerTo(request, *files, *named, encoder);
        if (!sendAll(STDIN_FILENO, bytesOf(reply)) || !sendAll(STDIN_FILENO, body)) {
            return 0;
        }
    }
}

} // namespace opensu::stream
