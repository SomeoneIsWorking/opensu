// pad_handover — opensu-pads lending its open devices to the seat's openSU: a Unix socket in the
// service's directory, one session at a time, each device sent once with its descriptor
// (SCM_RIGHTS) and what it is; a session ends when either side closes it, and the service then
// reads its devices again. Only the seat's active user may hold a session.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <sys/types.h>

namespace opensu::gamepad {

/// The session socket's name in the service's directory.
inline constexpr std::string_view padHandoverSocket = "session";

/// A descriptor this process owns; closed with it.
class OwnedFd {
  public:
    OwnedFd() = default;
    explicit OwnedFd(int fd) noexcept : fd_{fd} {
    }
    OwnedFd(const OwnedFd&) = delete;
    OwnedFd& operator=(const OwnedFd&) = delete;
    OwnedFd(OwnedFd&& other) noexcept;
    OwnedFd& operator=(OwnedFd&& other) noexcept;
    ~OwnedFd();

    [[nodiscard]] int get() const noexcept {
        return fd_;
    }
    [[nodiscard]] explicit operator bool() const noexcept {
        return fd_ >= 0;
    }
    /// Hands the descriptor over; this no longer closes it.
    [[nodiscard]] int release() noexcept;

  private:
    int fd_{-1};
};

/// What a lent descriptor is.
enum class LentRole : std::uint8_t {
    /// A controller's evdev node, grabbed, opened read-only.
    Pad,
    /// The same controller opened for its motors.
    Motors,
    /// Its motion sensors.
    Motion,
    /// The controller's service pad: its uinput descriptor, or its uhid one for a kind made through uhid.
    Output,
    /// The service pad's motion node (an Xbox pad's, `VirtualPad`'s motion), sent before `Output`.
    OutputMotion,
};

/// One device lent, or one gone (`fd` empty).
struct LentDevice {
    LentRole role{LentRole::Pad};
    /// The physical node it is or stands for: "event7".
    std::string node;
    /// For an Output: its kind (`VirtualPad::Kind` as a number) and its own evdev node.
    std::uint8_t kind{0};
    std::filesystem::path outputNode;
    OwnedFd fd;
};

/// One lending session, from either side.
class PadHandoverSession {
  public:
    explicit PadHandoverSession(OwnedFd socket) : socket_{std::move(socket)} {
    }

    /// Readable when the other side sent devices, or closed.
    [[nodiscard]] int fd() const noexcept {
        return socket_.get();
    }
    /// Sends `device`, its descriptor duplicated into the other process. False when the session
    /// is gone.
    [[nodiscard]] bool send(const LentDevice& device) const;
    /// Says the devices of the physical node `node` are gone.
    [[nodiscard]] bool sendGone(std::string_view node) const;
    /// Takes what was sent since the last call; nothing when the session ended.
    [[nodiscard]] std::optional<std::vector<LentDevice>> receive();

  private:
    OwnedFd socket_;
    std::string pending_;
};

/// The service's end: the socket every session is accepted from.
class PadLender {
  public:
    /// Listens at `directory`/`padHandoverSocket`; throws std::system_error when it cannot.
    explicit PadLender(const std::filesystem::path& directory);

    /// Readable when a session asks to start.
    [[nodiscard]] int fd() const noexcept {
        return listening_.get();
    }
    /// The session asked for, when its peer is user `allowed`; nothing otherwise, closed.
    [[nodiscard]] std::optional<PadHandoverSession> accept(uid_t allowed) const;

  private:
    OwnedFd listening_;
};

/// The shell's end: a session with the service in `directory`, or nothing when none listens.
[[nodiscard]] std::optional<PadHandoverSession> borrowPads(const std::filesystem::path& directory);

} // namespace opensu::gamepad
