#include "procfs.hpp"

namespace paintedwall::launch::procfs {

std::string read(ProcessId /*pid*/, std::string_view /*entry*/) {
    return {};
}

bool running(ProcessId /*pid*/) {
    return false;
}

std::string name(ProcessId /*pid*/) {
    return {};
}

std::string executableName(ProcessId /*pid*/) {
    return {};
}

std::optional<std::uint64_t> startTime(ProcessId /*pid*/) {
    return std::nullopt;
}

bool inUnit(ProcessId /*pid*/, std::string_view /*unit*/) {
    return false;
}

std::string flatpakApp(ProcessId /*pid*/) {
    return {};
}

} // namespace paintedwall::launch::procfs
