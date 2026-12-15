// pad_service_lock — `<padServiceDir>/pads.lock`, which opensu-pads holds (flock) while it serves
// the pads, so the shell leaves the pads it serves to it and reads its pads instead. The lock goes
// with the process, however it ends.
#pragma once

#include <filesystem>
#include <string_view>

namespace opensu::gamepad {

/// opensu-pads' own directory (systemd's `RuntimeDirectory=`): its lock and the axes it publishes.
inline constexpr std::string_view padServiceDir = "/run/opensu-pads";
/// The lock's file name in that directory.
inline constexpr std::string_view padServiceLockFile = "pads.lock";

class PadServiceLock {
  public:
    /// Takes the lock in `directory`; throws std::system_error when the file cannot be opened, and
    /// std::runtime_error when another process holds it.
    explicit PadServiceLock(const std::filesystem::path& directory);
    PadServiceLock(const PadServiceLock&) = delete;
    PadServiceLock& operator=(const PadServiceLock&) = delete;
    PadServiceLock(PadServiceLock&&) = delete;
    PadServiceLock& operator=(PadServiceLock&&) = delete;
    /// Lets the lock go.
    ~PadServiceLock();

    /// Whether a process holds the lock in `directory` now; false for an empty path.
    [[nodiscard]] static bool held(const std::filesystem::path& directory);

  private:
    int fd_{-1};
};

} // namespace opensu::gamepad
