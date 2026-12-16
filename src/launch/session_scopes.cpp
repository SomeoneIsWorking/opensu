#include "session_scopes.hpp"

#include <charconv>
#include <fstream>
#include <limits>
#include <sstream>

#include "command.hpp"
#include "lucent/log.h"

namespace opensu::launch {
namespace {

constexpr auto systemctlWait = std::chrono::seconds{30};
constexpr std::string_view cgroupRoot = "/sys/fs/cgroup";

std::uint64_t numberOf(std::string_view text) {
    std::uint64_t value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc{} && end != text.data() ? value : 0;
}

/// A cgroup file whole; empty when it cannot be read.
std::string cgroupFile(const std::string& cgroup, std::string_view name) {
    std::ifstream in{std::string{cgroupRoot} + cgroup + "/" + std::string{name}};
    std::ostringstream text;
    text << in.rdbuf();
    return in ? text.str() : std::string{};
}

} // namespace

std::vector<ScopeUse> parseScopeShow(std::string_view show) {
    std::vector<ScopeUse> scopes;
    ScopeUse current;
    const auto finish = [&] {
        if (!current.unit.empty()) {
            scopes.push_back(std::move(current));
        }
        current = ScopeUse{};
    };
    while (!show.empty()) {
        const std::size_t end = show.find('\n');
        const std::string_view line = show.substr(0, end);
        show = end == std::string_view::npos ? std::string_view{} : show.substr(end + 1);
        if (line.empty()) {
            finish();
            continue;
        }
        const std::size_t equals = line.find('=');
        if (equals == std::string_view::npos) {
            continue;
        }
        const std::string_view key = line.substr(0, equals);
        const std::string_view value = line.substr(equals + 1);
        if (key == "Id") {
            current.unit = value;
        } else if (key == "ControlGroup") {
            current.cgroup = value;
        } else if (key == "ActiveEnterTimestamp" && value.starts_with('@')) {
            if (const std::uint64_t seconds = numberOf(value.substr(1)); seconds > 0) {
                current.since = std::chrono::system_clock::time_point{
                    std::chrono::seconds{static_cast<std::int64_t>(seconds)}};
            }
        }
    }
    finish();
    return scopes;
}

std::uint64_t cpuMicrosOf(std::string_view cpuStat) {
    constexpr std::string_view key = "usage_usec ";
    while (!cpuStat.empty()) {
        const std::size_t end = cpuStat.find('\n');
        const std::string_view line = cpuStat.substr(0, end);
        if (line.starts_with(key)) {
            return numberOf(line.substr(key.size()));
        }
        cpuStat = end == std::string_view::npos ? std::string_view{} : cpuStat.substr(end + 1);
    }
    return 0;
}

std::vector<ScopeUse> sessionScopes(std::string_view session) {
    const auto listed = runCaptured("systemctl", {"--user", "list-units", "--type=scope",
                                                  "--state=active", "--plain", "--no-legend",
                                                  "--no-pager", std::string{session} + "-*"});
    if (!listed) {
        return {};
    }
    std::vector<std::string> args{"--user",       "show", "--timestamp=unix",    "-p", "Id", "-p",
                                  "ControlGroup", "-p",   "ActiveEnterTimestamp"};
    std::istringstream lines{listed->output};
    std::string unit;
    const std::size_t before = args.size();
    while (lines >> unit) {
        args.push_back(unit);
        lines.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }
    if (args.size() == before) {
        return {};
    }
    const auto shown = runCaptured("systemctl", args);
    if (!shown) {
        return {};
    }
    std::vector<ScopeUse> scopes = parseScopeShow(shown->output);
    for (ScopeUse& scope : scopes) {
        if (scope.cgroup.empty()) {
            continue;
        }
        scope.cpuMicros = cpuMicrosOf(cgroupFile(scope.cgroup, "cpu.stat"));
        scope.memoryBytes = numberOf(cgroupFile(scope.cgroup, "memory.current"));
    }
    return scopes;
}

bool stopScope(const std::string& unit) {
    if (runCommand("systemctl", {"--user", "stop", unit}, systemctlWait) != 0) {
        lucent::warn("launch", "systemctl stop {} failed", unit);
        return false;
    }
    return true;
}

} // namespace opensu::launch
