#include "pad_handover.hpp"

#include <array>
#include <cerrno>
#include <cstring>
#include <string>
#include <system_error>
#include <utility>

#include <fcntl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "lucent/log.h"

namespace opensu::gamepad {

namespace {

constexpr std::size_t maxMessage = 512;

std::system_error lastError(const std::string& what) {
    return std::system_error{errno, std::generic_category(), what};
}

/// A socket's address; a path too long for one is reached through its open directory, which
/// `directory` keeps open until the address is used.
struct SocketAddress {
    sockaddr_un address{};
    OwnedFd directory;
};

SocketAddress addressOf(const std::filesystem::path& path) {
    SocketAddress socket;
    socket.address.sun_family = AF_UNIX;
    std::string text = path.string();
    if (text.size() >= sizeof(socket.address.sun_path)) {
        socket.directory =
            OwnedFd{::open(path.parent_path().c_str(), O_PATH | O_DIRECTORY | O_CLOEXEC)};
        if (!socket.directory) {
            throw lastError("open " + path.parent_path().string());
        }
        text = "/proc/self/fd/" + std::to_string(socket.directory.get()) + "/" +
               path.filename().string();
    }
    if (text.size() >= sizeof(socket.address.sun_path)) {
        throw std::system_error{ENAMETOOLONG, std::generic_category(), text};
    }
    std::memcpy(socket.address.sun_path, text.c_str(), text.size() + 1);
    return socket;
}

std::string_view roleName(LentRole role) {
    switch (role) {
    case LentRole::Pad:
        return "pad";
    case LentRole::Motors:
        return "motors";
    case LentRole::Motion:
        return "motion";
    case LentRole::Output:
        return "output";
    case LentRole::OutputMotion:
        return "output-motion";
    }
    return "pad";
}

std::optional<LentRole> roleNamed(std::string_view name) {
    for (const LentRole role : {LentRole::Pad, LentRole::Motors, LentRole::Motion, LentRole::Output,
                                LentRole::OutputMotion}) {
        if (roleName(role) == name) {
            return role;
        }
    }
    return std::nullopt;
}

/// The words of a line, split at spaces.
std::vector<std::string_view> wordsOf(std::string_view line) {
    std::vector<std::string_view> words;
    while (!line.empty()) {
        const std::size_t space = line.find(' ');
        words.push_back(line.substr(0, space));
        line = space == std::string_view::npos ? std::string_view{} : line.substr(space + 1);
    }
    return words;
}

bool sendLine(int socket, const std::string& line, int fd) {
    iovec part{const_cast<char*>(line.data()), line.size()};
    msghdr message{};
    message.msg_iov = &part;
    message.msg_iovlen = 1;
    alignas(cmsghdr) std::array<char, CMSG_SPACE(sizeof(int))> control{};
    if (fd >= 0) {
        message.msg_control = control.data();
        message.msg_controllen = control.size();
        cmsghdr* header = CMSG_FIRSTHDR(&message);
        header->cmsg_level = SOL_SOCKET;
        header->cmsg_type = SCM_RIGHTS;
        header->cmsg_len = CMSG_LEN(sizeof(int));
        std::memcpy(CMSG_DATA(header), &fd, sizeof(int));
    }
    return ::sendmsg(socket, &message, MSG_NOSIGNAL) == static_cast<ssize_t>(line.size());
}

} // namespace

OwnedFd::OwnedFd(OwnedFd&& other) noexcept : fd_{std::exchange(other.fd_, -1)} {
}

OwnedFd& OwnedFd::operator=(OwnedFd&& other) noexcept {
    if (this != &other) {
        if (fd_ >= 0) {
            ::close(fd_);
        }
        fd_ = std::exchange(other.fd_, -1);
    }
    return *this;
}

OwnedFd::~OwnedFd() {
    if (fd_ >= 0) {
        ::close(fd_);
    }
}

int OwnedFd::release() noexcept {
    return std::exchange(fd_, -1);
}

bool PadHandoverSession::send(const LentDevice& device) const {
    const std::string line = "lend " + std::string{roleName(device.role)} + " " + device.node +
                             " " + std::to_string(device.kind) + " " + device.outputNode.string() +
                             "\n";
    return line.size() <= maxMessage && sendLine(socket_.get(), line, device.fd.get());
}

bool PadHandoverSession::sendGone(std::string_view node) const {
    return sendLine(socket_.get(), "gone " + std::string{node} + "\n", -1);
}

std::optional<std::vector<LentDevice>> PadHandoverSession::receive() {
    std::vector<LentDevice> received;
    for (;;) {
        std::array<char, maxMessage> buffer{};
        iovec part{buffer.data(), buffer.size()};
        msghdr message{};
        message.msg_iov = &part;
        message.msg_iovlen = 1;
        alignas(cmsghdr) std::array<char, CMSG_SPACE(sizeof(int))> control{};
        message.msg_control = control.data();
        message.msg_controllen = control.size();
        const ssize_t got = ::recvmsg(socket_.get(), &message, MSG_DONTWAIT | MSG_CMSG_CLOEXEC);
        if (got == 0 || (got < 0 && errno != EAGAIN && errno != EINTR)) {
            return std::nullopt;
        }
        if (got < 0) {
            return received;
        }
        OwnedFd fd;
        for (cmsghdr* header = CMSG_FIRSTHDR(&message); header != nullptr;
             header = CMSG_NXTHDR(&message, header)) {
            if (header->cmsg_level == SOL_SOCKET && header->cmsg_type == SCM_RIGHTS) {
                int passed = -1;
                std::memcpy(&passed, CMSG_DATA(header), sizeof(int));
                fd = OwnedFd{passed};
            }
        }
        pending_.append(buffer.data(), static_cast<std::size_t>(got));
        const std::size_t end = pending_.find('\n');
        if (end == std::string::npos) {
            continue;
        }
        const std::string line = pending_.substr(0, end);
        pending_.erase(0, end + 1);
        const std::vector<std::string_view> words = wordsOf(line);
        if (words.size() == 2 && words[0] == "gone") {
            received.push_back(LentDevice{.role = LentRole::Pad,
                                          .node = std::string{words[1]},
                                          .kind = 0,
                                          .outputNode = {},
                                          .fd = OwnedFd{}});
            continue;
        }
        const std::optional<LentRole> role =
            words.size() >= 4 && words[0] == "lend" ? roleNamed(words[1]) : std::nullopt;
        if (!role || !fd) {
            lucent::warn("gamepad", "pad session: a message that is no device: {}", line);
            continue;
        }
        received.push_back(
            LentDevice{.role = *role,
                       .node = std::string{words[2]},
                       .kind = static_cast<std::uint8_t>(std::stoi(std::string{words[3]})),
                       .outputNode = words.size() > 4 ? std::filesystem::path{std::string{words[4]}}
                                                      : std::filesystem::path{},
                       .fd = std::move(fd)});
    }
}

PadLender::PadLender(const std::filesystem::path& directory) {
    const std::filesystem::path path = directory / padHandoverSocket;
    listening_ = OwnedFd{::socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0)};
    if (!listening_) {
        throw lastError("socket");
    }
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    const SocketAddress address = addressOf(path);
    if (::bind(listening_.get(), reinterpret_cast<const sockaddr*>(&address.address),
               sizeof(address.address)) != 0 ||
        ::chmod(path.c_str(), 0666) != 0 || ::listen(listening_.get(), 2) != 0) {
        throw lastError("listen at " + path.string());
    }
}

std::optional<PadHandoverSession> PadLender::accept(uid_t allowed) const {
    OwnedFd peer{::accept4(listening_.get(), nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK)};
    if (!peer) {
        return std::nullopt;
    }
    ucred credentials{};
    socklen_t size = sizeof(credentials);
    if (::getsockopt(peer.get(), SOL_SOCKET, SO_PEERCRED, &credentials, &size) != 0 ||
        credentials.uid != allowed) {
        lucent::warn("gamepad", "pad session refused: uid {} is not the seat's user {}",
                     credentials.uid, allowed);
        return std::nullopt;
    }
    return PadHandoverSession{std::move(peer)};
}

std::optional<PadHandoverSession> borrowPads(const std::filesystem::path& directory) {
    OwnedFd socket{::socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0)};
    if (!socket) {
        return std::nullopt;
    }
    const SocketAddress address = addressOf(directory / padHandoverSocket);
    if (::connect(socket.get(), reinterpret_cast<const sockaddr*>(&address.address),
                  sizeof(address.address)) != 0) {
        return std::nullopt;
    }
    return PadHandoverSession{std::move(socket)};
}

} // namespace opensu::gamepad
