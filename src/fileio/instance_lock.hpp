// instance_lock — one holder of a file at a time across processes: one openSU at a time, so a
// second launch does not start a second shell and a second Steam client, one per profile on the
// LAN (`lan::LanNode`), and one fumarole logon at a time (`library::fumarole::Installs`). One
// backend per OS, picked in CMakeLists.txt: `flock` on POSIX
// (`instance_lock_posix.cpp`), an unshared open on Windows (`instance_lock_win32.cpp`).
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>

namespace opensu::fileio {

/// Whether taking a lock another holds waits for it to be let go, or gives up at once.
enum class LockWait : std::uint8_t { No, Yes };

class InstanceLock {
  public:
    explicit InstanceLock(const std::filesystem::path& file, LockWait wait = LockWait::No);
    ~InstanceLock();
    InstanceLock(const InstanceLock&) = delete;
    InstanceLock& operator=(const InstanceLock&) = delete;
    InstanceLock(InstanceLock&&) = delete;
    InstanceLock& operator=(InstanceLock&&) = delete;

    /// Whether this process took the lock; false when another holds it (and it did not wait) or
    /// the file cannot be opened.
    [[nodiscard]] bool held() const noexcept {
        return held_;
    }

  private:
    /// What the OS's backend keeps open while the lock is held.
    struct File;

    std::unique_ptr<File> file_;
    bool held_{false};
};

} // namespace opensu::fileio
