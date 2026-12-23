// procfs — one process's entries under /proc, the one reader of them: `procfs_linux.cpp` on
// Linux, `procfs_none.cpp` (no /proc) elsewhere.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "process_id.hpp"

namespace opensu::launch::procfs {

/// Whether this OS has /proc, so the questions below can be answered.
[[nodiscard]] bool available();
/// `/proc/<pid>/<entry>` whole; empty when the process is gone, even mid-read.
[[nodiscard]] std::string read(ProcessId pid, std::string_view entry);
/// Whether `pid` exists and has not exited (a zombie has).
[[nodiscard]] bool running(ProcessId pid);
/// `pid`'s command name (`comm`); empty when it is gone.
[[nodiscard]] std::string name(ProcessId pid);
/// The file name of the executable `pid` runs (`exe`), also once that file is replaced; empty when
/// it is gone or this process may not read it. Unlike `comm`, a symlink it was started through does
/// not change it.
[[nodiscard]] std::string executableName(ProcessId pid);
/// When `pid` started, in clock ticks after boot (`stat`'s 22nd field), as polkit names a process.
[[nodiscard]] std::optional<std::uint64_t> startTime(ProcessId pid);
/// What a process costs, as /proc counts it.
struct Usage {
    /// CPU time used so far, user and system, in clock ticks (`sysconf(_SC_CLK_TCK)`).
    std::uint64_t cpuTicks{0};
    /// Memory resident now, in bytes.
    std::uint64_t residentBytes{0};
    /// The real user id it runs as.
    std::uint32_t uid{0};
};

/// What `pid` costs now; nothing when it is gone or this OS has no /proc.
[[nodiscard]] std::optional<Usage> usage(ProcessId pid);
/// How many clock ticks `Usage::cpuTicks` counts a second; 0 without /proc.
[[nodiscard]] std::uint64_t ticksPerSecond();
/// The name of user `uid`; its number when it has none, empty without /proc.
[[nodiscard]] std::string userName(std::uint32_t uid);
/// This process's real user id; 0 without /proc.
[[nodiscard]] std::uint32_t ownUid();
/// Whether `pid`'s cgroup path names systemd `unit`.
[[nodiscard]] bool inUnit(ProcessId pid, std::string_view unit);
/// The Flatpak app id `pid` runs in, the `name=` of its sandbox's `/.flatpak-info`; empty outside
/// one. A sandbox's command lines name only its command (`bwrap --args 75 -- eden`).
[[nodiscard]] std::string flatpakApp(ProcessId pid);

} // namespace opensu::launch::procfs
