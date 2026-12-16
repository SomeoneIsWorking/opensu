#include "procfs.hpp"

namespace opensu::launch::procfs {

bool available() {
    return false;
}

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

std::optional<Usage> usage(ProcessId /*pid*/) {
    return std::nullopt;
}

std::uint64_t ticksPerSecond() {
    return 0;
}

std::string userName(std::uint32_t /*uid*/) {
    return {};
}

std::uint32_t ownUid() {
    return 0;
}

bool inUnit(ProcessId /*pid*/, std::string_view /*unit*/) {
    return false;
}

std::string flatpakApp(ProcessId /*pid*/) {
    return {};
}

} // namespace opensu::launch::procfs
