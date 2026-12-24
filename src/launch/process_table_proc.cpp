#include "process_table.hpp"

#include <charconv>
#include <csignal>
#include <memory>

#include <dirent.h>

#include "procfs.hpp"

namespace opensu::launch::table {

namespace {

struct CloseDirectory {
    void operator()(DIR* directory) const noexcept {
        ::closedir(directory);
    }
};

/// The whole of `text` as a pid, or -1.
ProcessId pidIn(const std::string& text) {
    ProcessId pid = -1;
    const char* end = text.c_str() + text.size();
    const auto [at, error] = std::from_chars(text.c_str(), end, pid);
    return error == std::errc{} && at == end ? pid : ProcessId{-1};
}

} // namespace

bool available() {
    return true;
}

/// Every pid in /proc.
std::vector<ProcessId> pids() {
    std::vector<ProcessId> found;
    const std::unique_ptr<DIR, CloseDirectory> proc{::opendir("/proc")};
    while (const dirent* entry = proc ? ::readdir(proc.get()) : nullptr) {
        if (const ProcessId pid = pidIn(entry->d_name); pid >= 0) {
            found.push_back(pid);
        }
    }
    return found;
}

/// The command name in /proc/<pid>/stat can hold spaces and parentheses, so the fields are read
/// after its last ')'.
ProcessId parentOf(ProcessId pid) {
    const std::string text = procfs::read(pid, "stat");
    const std::size_t close = text.rfind(')');
    // ") S 1234 ": the state is one letter.
    const std::size_t parent = close + 4;
    if (close == std::string::npos || parent >= text.size()) {
        return -1;
    }
    return pidIn(text.substr(parent, text.find(' ', parent) - parent));
}

std::string commandLine(ProcessId pid) {
    return procfs::read(pid, "cmdline");
}

bool kill(ProcessId pid) {
    return ::kill(pid, SIGKILL) == 0;
}

bool terminate(ProcessId pid) {
    return ::kill(pid, SIGTERM) == 0;
}

} // namespace opensu::launch::table
