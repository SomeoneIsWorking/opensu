#include "locations.hpp"

#include <array>
#include <system_error>
#include <utility>

#include "lucent/log.h"

namespace paintedwall::config {
namespace {

namespace fs = std::filesystem;

/// Moves what `former` holds into `current`: the whole folder when `current` is not there, else
/// each entry `current` lacks, merging folders both have; `current`'s own entries win.
void moveInto(const fs::path& former, const fs::path& current) {
    std::error_code error;
    if (!fs::exists(fs::symlink_status(current, error))) {
        fs::create_directories(current.parent_path(), error);
        fs::rename(former, current, error);
        if (error) {
            lucent::warn("config", "cannot move {} to {}: {}", former.string(), current.string(),
                         error.message());
        }
        return;
    }
    for (const fs::directory_entry& entry : fs::directory_iterator{former, error}) {
        const fs::path target = current / entry.path().filename();
        if (!fs::exists(fs::symlink_status(target, error))) {
            fs::rename(entry.path(), target, error);
            if (error) {
                lucent::warn("config", "cannot move {} to {}: {}", entry.path().string(),
                             target.string(), error.message());
            }
        } else if (entry.is_directory(error) && fs::is_directory(target, error)) {
            moveInto(entry.path(), target);
        }
    }
    // Left behind only while it still holds what `current` already had.
    fs::remove(former, error);
}

} // namespace

void Locations::adopt(const Locations& former) const {
    const std::array<std::pair<const fs::path*, const fs::path*>, 4> pairs{{
        {&former.configDir, &configDir},
        {&former.dataDir, &dataDir},
        {&former.cacheDir, &cacheDir},
        {&former.stateDir, &stateDir},
    }};
    for (const auto& [from, to] : pairs) {
        std::error_code error;
        if (*from == *to || !fs::is_directory(*from, error)) {
            continue;
        }
        lucent::info("config", "moving {} into {}", from->string(), to->string());
        moveInto(*from, *to);
    }
}

} // namespace paintedwall::config
