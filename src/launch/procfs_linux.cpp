#include "procfs.hpp"

#include <array>
#include <cerrno>
#include <charconv>
#include <climits>
#include <string_view>

#include <fcntl.h>
#include <pwd.h>
#include <unistd.h>

namespace opensu::launch::procfs {

/// A gone process's entries fail read() with ESRCH, where libstdc++'s filebuf would throw.
std::string read(ProcessId pid, std::string_view entry) {
    const std::string path = "/proc/" + std::to_string(pid) + "/" + std::string{entry};
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return {};
    }
    std::string text;
    std::array<char, 4096> chunk{};
    ssize_t got = 0;
    while ((got = ::read(fd, chunk.data(), chunk.size())) != 0) {
        if (got < 0 && errno != EINTR) {
            break;
        }
        if (got > 0) {
            text.append(chunk.data(), static_cast<std::size_t>(got));
        }
    }
    ::close(fd);
    return got < 0 ? std::string{} : text;
}

bool available() {
    return true;
}

/// The state follows the command name's last ')', since the name can hold either parenthesis.
bool running(ProcessId pid) {
    const std::string stat = read(pid, "stat");
    const std::size_t close = stat.rfind(')');
    return close != std::string::npos && close + 2 < stat.size() && stat[close + 2] != 'Z';
}

std::string name(ProcessId pid) {
    std::string comm = read(pid, "comm");
    if (!comm.empty() && comm.back() == '\n') {
        comm.pop_back();
    }
    return comm;
}

std::string executableName(ProcessId pid) {
    std::array<char, PATH_MAX> target{};
    const std::string link = "/proc/" + std::to_string(pid) + "/exe";
    const ssize_t length = ::readlink(link.c_str(), target.data(), target.size());
    if (length <= 0) {
        return {};
    }
    std::string_view path{target.data(), static_cast<std::size_t>(length)};
    constexpr std::string_view replaced = " (deleted)";
    if (path.ends_with(replaced)) {
        path.remove_suffix(replaced.size());
    }
    return std::string{path.substr(path.rfind('/') + 1)};
}

namespace {

/// Field `field` (1-based, as proc(5) counts) of a `stat` line, from the state on; the name before
/// it can hold spaces and either parenthesis, so the count starts after its last ')'.
std::optional<std::uint64_t> statField(std::string_view stat, int field) {
    constexpr int stateField = 3;
    std::size_t at = stat.rfind(')');
    if (at == std::string_view::npos || field < stateField) {
        return std::nullopt;
    }
    for (int skipped = stateField - 1; skipped < field; ++skipped) {
        at = stat.find(' ', at + 1);
        if (at == std::string_view::npos) {
            return std::nullopt;
        }
    }
    std::uint64_t value = 0;
    const char* first = stat.data() + at + 1;
    const auto [end, error] = std::from_chars(first, stat.data() + stat.size(), value);
    if (error != std::errc{} || end == first) {
        return std::nullopt;
    }
    return value;
}

/// The first number after `key` in `/proc/<pid>/status`.
std::optional<std::uint64_t> statusNumber(std::string_view status, std::string_view key) {
    const std::size_t at = status.find(key);
    if (at == std::string_view::npos) {
        return std::nullopt;
    }
    std::size_t first = at + key.size();
    while (first < status.size() && (status[first] == ' ' || status[first] == '\t')) {
        ++first;
    }
    std::uint64_t value = 0;
    const auto [end, error] =
        std::from_chars(status.data() + first, status.data() + status.size(), value);
    if (error != std::errc{} || end == status.data() + first) {
        return std::nullopt;
    }
    return value;
}

} // namespace

std::optional<std::uint64_t> startTime(ProcessId pid) {
    constexpr int startField = 22;
    return statField(read(pid, "stat"), startField);
}

std::optional<Usage> usage(ProcessId pid) {
    constexpr int userField = 14;
    constexpr int systemField = 15;
    const std::string stat = read(pid, "stat");
    const std::optional<std::uint64_t> user = statField(stat, userField);
    const std::optional<std::uint64_t> system = statField(stat, systemField);
    // statm's second number is the resident pages.
    const std::string statm = read(pid, "statm");
    const std::size_t space = statm.find(' ');
    std::uint64_t pages = 0;
    const std::optional<std::uint64_t> uid = statusNumber(read(pid, "status"), "\nUid:");
    if (!user || !system || !uid || space == std::string::npos ||
        std::from_chars(statm.data() + space + 1, statm.data() + statm.size(), pages).ec !=
            std::errc{}) {
        return std::nullopt;
    }
    const long pageSize = ::sysconf(_SC_PAGESIZE);
    return Usage{.cpuTicks = *user + *system,
                 .residentBytes = pages * static_cast<std::uint64_t>(pageSize > 0 ? pageSize : 0),
                 .uid = static_cast<std::uint32_t>(*uid)};
}

std::uint64_t ticksPerSecond() {
    const long ticks = ::sysconf(_SC_CLK_TCK);
    return ticks > 0 ? static_cast<std::uint64_t>(ticks) : 0;
}

std::string userName(std::uint32_t uid) {
    std::array<char, 1024> buffer{};
    passwd entry{};
    passwd* found = nullptr;
    if (::getpwuid_r(uid, &entry, buffer.data(), buffer.size(), &found) == 0 && found != nullptr &&
        found->pw_name != nullptr) {
        return found->pw_name;
    }
    return std::to_string(uid);
}

std::uint32_t ownUid() {
    return ::getuid();
}

bool inUnit(ProcessId pid, std::string_view unit) {
    return read(pid, "cgroup").find(unit) != std::string::npos;
}

std::string flatpakApp(ProcessId pid) {
    constexpr std::string_view key = "\nname=";
    const std::string info = "\n" + read(pid, "root/.flatpak-info");
    const std::size_t at = info.find(key);
    if (at == std::string::npos) {
        return {};
    }
    const std::size_t first = at + key.size();
    return info.substr(first, info.find('\n', first) - first);
}

} // namespace opensu::launch::procfs
