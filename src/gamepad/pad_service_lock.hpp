// pad_service_lock — `<runtimeDir>/pads.lock`, which opensu-pads holds (flock) while it serves the
// pads, so the shell leaves the pads it serves to it and reads its pads instead. The service writes
// its pid there once it holds it, which a shell already running sees. The lock goes with the
// process, however it ends.
#pragma once

#include <filesystem>
#include <string_view>

namespace opensu::gamepad {

/// The lock's file name in openSU's runtime directory.
inline constexpr std::string_view padServiceLockFile = "pads.lock";

class PadServiceLock {
  public:
    /// Takes the lock at `file`; throws std::system_error when the file cannot be opened, and
    /// std::runtime_error when another process holds it.
    explicit PadServiceLock(const std::filesystem::path& file);
    PadServiceLock(const PadServiceLock&) = delete;
    PadServiceLock& operator=(const PadServiceLock&) = delete;
    PadServiceLock(PadServiceLock&&) = delete;
    PadServiceLock& operator=(PadServiceLock&&) = delete;
    /// Lets the lock go.
    ~PadServiceLock();

    /// Whether a process holds the lock at `file` now; false for an empty path.
    [[nodiscard]] static bool held(const std::filesystem::path& file);

  private:
    int fd_{-1};
};

} // namespace opensu::gamepad
