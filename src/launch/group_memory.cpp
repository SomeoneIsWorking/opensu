#include "group_memory.hpp"

#include <algorithm>
#include <fstream>
#include <string>
#include <string_view>

namespace opensu::launch {
namespace {

constexpr std::uint64_t mebibyte = std::uint64_t{1} << 20;
/// Small enough that a game going on waits for no more than a moment.
constexpr std::uint64_t step = 64 * mebibyte;
/// Swap left for the rest of the machine.
constexpr std::uint64_t keptFree = 2048 * mebibyte;
/// A step that moved less found nothing more to move.
constexpr std::uint64_t worthwhile = 8 * mebibyte;

std::uint64_t held(const std::filesystem::path& group) {
    std::uint64_t bytes = 0;
    std::ifstream{group / "memory.current"} >> bytes;
    return bytes;
}

/// Asks the kernel to move out `bytes`; false when not all of it went.
bool reclaim(const std::filesystem::path& group, const std::string& bytes) {
    std::ofstream file{group / "memory.reclaim"};
    file << bytes << std::flush;
    return file.good();
}

} // namespace

std::uint64_t freeSwap() {
    std::ifstream info{"/proc/meminfo"};
    std::string name;
    std::uint64_t kibibytes = 0;
    std::string unit;
    while (info >> name >> kibibytes && std::getline(info, unit)) {
        if (name == "SwapFree:") {
            return kibibytes * 1024;
        }
    }
    return 0;
}

MovedOut moveOut(const std::filesystem::path& group, const std::stop_token& stop,
                 const std::function<std::uint64_t()>& swap) {
    MovedOut moved;
    moved.before = held(group);
    moved.after = moved.before;
    // 200 leaves the files the game mapped, which the kernel drops by itself. Older kernels take no
    // swappiness here.
    std::string_view how = " swappiness=200";
    while (!stop.stop_requested() && moved.after > 0) {
        if (swap() < keptFree + step) {
            moved.swapShort = true;
            break;
        }
        const std::uint64_t before = moved.after;
        const bool all = reclaim(group, std::to_string(std::min(step, before)) + std::string{how});
        moved.after = held(group);
        if (moved.after + worthwhile <= before) {
            continue;
        }
        if (all || how.empty()) {
            break;
        }
        how = {};
    }
    return moved;
}

} // namespace opensu::launch
