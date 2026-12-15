// seat_user — who is at the machine, for opensu-pads, a system service: the user of seat0's active
// session, followed through logind, and the folder that user's openSU settings are in.
#pragma once

#include <filesystem>
#include <optional>

#include <sys/types.h>

struct sd_login_monitor;

namespace opensu::pad_service {

class SeatUser {
  public:
    /// Watches logind's sessions; throws std::system_error when it cannot.
    SeatUser();
    SeatUser(const SeatUser&) = delete;
    SeatUser& operator=(const SeatUser&) = delete;
    SeatUser(SeatUser&&) = delete;
    SeatUser& operator=(SeatUser&&) = delete;
    ~SeatUser();

    /// Readable when a session starts or ends, or another becomes the seat's; then `clear`.
    [[nodiscard]] int fd() const noexcept;
    void clear();

    /// seat0's active user now; nothing while no one is signed in there.
    [[nodiscard]] static std::optional<uid_t> uid();

    /// openSU's settings folder of seat0's active user now, under that user's home as the XDG
    /// defaults place it; nothing while no one is signed in there.
    [[nodiscard]] static std::optional<std::filesystem::path> configDir();

  private:
    sd_login_monitor* monitor_{nullptr};
};

} // namespace opensu::pad_service
