// session_scopes — the systemd scopes an openSU runs its children in (`<session>-<what>.scope`: a
// game, the browser, the stage, Steam), with when each started and what it costs as its cgroup
// counts it; and stopping one. Read through `systemctl --user` and the cgroup's own files; empty
// where there is no systemd.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::launch {

/// One active scope of a session.
struct ScopeUse {
    std::string unit{};
    std::optional<std::chrono::system_clock::time_point> since{};
    /// CPU time used so far, in microseconds (`cpu.stat` `usage_usec`).
    std::uint64_t cpuMicros{0};
    /// Memory charged to it now, in bytes (`memory.current`).
    std::uint64_t memoryBytes{0};
    /// Its cgroup, as `systemctl show` names it (`/user.slice/.../x.scope`).
    std::string cgroup{};

    bool operator==(const ScopeUse&) const = default;
};

/// The scopes in `systemctl show -p Id -p ControlGroup -p ActiveEnterTimestamp
/// --timestamp=unix` output, one block per unit; their costs left at zero.
[[nodiscard]] std::vector<ScopeUse> parseScopeShow(std::string_view show);

/// `cpu.stat`'s `usage_usec`; 0 when it has none.
[[nodiscard]] std::uint64_t cpuMicrosOf(std::string_view cpuStat);

/// The active scopes named `<session>-*.scope`, each with its cost now. Runs systemctl twice.
[[nodiscard]] std::vector<ScopeUse> sessionScopes(std::string_view session);

/// Stops `unit` and waits for it; false when systemctl could not.
bool stopScope(const std::string& unit);

} // namespace opensu::launch
