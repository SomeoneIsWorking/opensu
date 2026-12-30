// group_memory — a held game's memory moved out to swap: the anonymous memory of its systemd scope,
// through the scope's cgroup v2 `memory.reclaim`, in steps, so it stops soon after it is asked to
// and leaves some swap free. The kernel reads it back as the game touches it.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <stop_token>

namespace opensu::launch {

struct MovedOut {
    /// What the scope held before and after, in bytes (`memory.current`).
    std::uint64_t before{0};
    std::uint64_t after{0};
    /// Swap was short, so the rest stayed.
    bool swapShort{false};
};

/// The swap left on this machine, in bytes; 0 for none.
[[nodiscard]] std::uint64_t freeSwap();

/// Moves out what the scope whose cgroup folder is `group` holds, until `stop` asks or `swap`
/// (`freeSwap`) says little is left. Blocks for as long as the disk takes.
MovedOut moveOut(const std::filesystem::path& group, const std::stop_token& stop,
                 const std::function<std::uint64_t()>& swap = freeSwap);

} // namespace opensu::launch
