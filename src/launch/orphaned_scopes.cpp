#include "orphaned_scopes.hpp"

#include <cctype>
#include <chrono>
#include <limits>
#include <sstream>
#include <utility>

#include "command.hpp"
#include "lucent/log.h"
#include "process_id.hpp"
#include "procfs.hpp"

namespace opensu::launch {
namespace {

/// The executable whose scopes these are.
constexpr std::string_view program = "opensu";
constexpr auto systemctlWait = std::chrono::seconds{30};

/// The pid in `<prefix><pid><suffix>`, or 0 when the name has another shape.
long ownerPid(const std::string& unit, std::string_view prefix, std::string_view suffix) {
    if (unit.size() <= prefix.size() + suffix.size() ||
        unit.compare(0, prefix.size(), prefix) != 0 ||
        unit.compare(unit.size() - suffix.size(), suffix.size(), suffix) != 0) {
        return 0;
    }
    const std::string digits =
        unit.substr(prefix.size(), unit.size() - prefix.size() - suffix.size());
    for (const char c : digits) {
        if (std::isdigit(static_cast<unsigned char>(c)) == 0) {
            return 0;
        }
    }
    return digits.size() > 9 ? 0 : std::stol(digits);
}

/// True when `pid` is a live (not exited) openSU.
bool liveOpenSU(ProcessId pid) {
    return procfs::running(pid) && procfs::executableName(pid) == program;
}

} // namespace

OrphanedScopes::OrphanedScopes(std::string family) : family_{std::move(family)} {
}

std::vector<std::string> OrphanedScopes::find(std::string_view suffix) const {
    std::vector<std::string> orphans;
    const auto listed = runCaptured(
        "systemctl", {"--user", "list-units", "--type=scope", "--state=active", "--plain",
                      "--no-legend", "--no-pager", family_ + "*" + std::string{suffix}});
    if (!listed) {
        return orphans;
    }
    std::istringstream lines{listed->output};
    std::string unit;
    while (lines >> unit) {
        const long pid = ownerPid(unit, family_, suffix);
        if (pid > 0 && pid != ownProcessId() && !liveOpenSU(static_cast<ProcessId>(pid))) {
            orphans.push_back(unit);
        }
        lines.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }
    return orphans;
}

bool OrphanedScopes::stop(const std::string& unit) {
    if (runCommand("systemctl", {"--user", "stop", unit}, systemctlWait) != 0) {
        lucent::warn("launch", "systemctl stop {} failed", unit);
        return false;
    }
    return true;
}

int OrphanedScopes::stopAll(std::string_view suffix) const {
    const std::vector<std::string> orphans = find(suffix);
    for (const std::string& unit : orphans) {
        lucent::warn("launch",
                     "ending {}, left behind by an earlier " OPENSU_DISPLAY_NAME " that died",
                     unit);
        static_cast<void>(stop(unit));
    }
    return static_cast<int>(orphans.size());
}

} // namespace opensu::launch
