#include "orphaned_scopes.hpp"

#include <cctype>
#include <limits>
#include <sstream>
#include <utility>

#include "command.hpp"
#include "lucent/log.h"
#include "process_id.hpp"
#include "procfs.hpp"
#include "session_scopes.hpp"

namespace opensu::launch {
namespace {

/// The executable whose scopes these are.
constexpr std::string_view program = "opensu";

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

/// True when `pid` is a live (not exited) openSU, or runs a program this process may not read, as
/// from a user namespace of its own.
bool mayBeOpenSU(ProcessId pid) {
    if (!procfs::running(pid)) {
        return false;
    }
    const std::string executable = procfs::executableName(pid);
    return executable.empty() || executable == program;
}

} // namespace

OrphanedScopes::OrphanedScopes(std::string family) : family_{std::move(family)} {
}

bool OrphanedScopes::leftBehind(std::string_view name, std::string_view suffix) const {
    const long pid = ownerPid(std::string{name}, family_, suffix);
    return pid > 0 && pid != ownProcessId() && procfs::available() &&
           !mayBeOpenSU(static_cast<ProcessId>(pid));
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
        if (leftBehind(unit, suffix)) {
            orphans.push_back(unit);
        }
        lines.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }
    return orphans;
}

int OrphanedScopes::stopAll(std::string_view suffix) const {
    const std::vector<std::string> orphans = find(suffix);
    for (const std::string& unit : orphans) {
        lucent::warn("launch",
                     "ending {}, left behind by an earlier " OPENSU_DISPLAY_NAME " that died",
                     unit);
        static_cast<void>(stopScope(unit));
    }
    return static_cast<int>(orphans.size());
}

} // namespace opensu::launch
