// process_table — the OS's table of running processes, under ProcessTree: /proc on Linux
// (`process_table_proc.cpp`), Toolhelp32 on Windows (`process_table_toolhelp.cpp`), libproc and
// sysctl on macOS (`process_table_darwin.cpp`), none on Android (`process_table_none.cpp`).
#pragma once

#include <string>
#include <vector>

#include "process_id.hpp"

namespace opensu::launch::table {

/// Whether this OS's table lists processes at all.
[[nodiscard]] bool available();
/// Every running process.
[[nodiscard]] std::vector<ProcessId> pids();
/// The parent of `pid`, or -1 when it exited.
[[nodiscard]] ProcessId parentOf(ProcessId pid);
/// `pid`'s command line, its arguments separated by NULs; empty when it exited.
[[nodiscard]] std::string commandLine(ProcessId pid);
/// The file name of `pid`'s program, as the first word of its command line names it (a Wine
/// process's is its Windows path); empty when it exited.
[[nodiscard]] std::string programOf(ProcessId pid);
/// Ends `pid` at once (SIGKILL). False when it could not be signalled.
bool kill(ProcessId pid);
/// Asks `pid` to end (SIGTERM), letting it close itself; Windows has no such ask and ends it as
/// `kill` does. False when it could not be signalled.
bool terminate(ProcessId pid);

} // namespace opensu::launch::table
