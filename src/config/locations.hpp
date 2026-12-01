// locations — where Painted Wall keeps its settings, its data, its cache, its logs and its
// per-login files on this OS, by Lucent's per-OS resolvers (`lucent/platform.h`). On Linux they are
// the XDG directories' `paintedwall` folders; the folder name is the build's
// (`PAINTEDWALL_LOCATION_NAME`, set in CMakeLists.txt). Folders left under the project's former
// name (`PAINTEDWALL_FORMER_LOCATION_NAME`, openSU's) are moved into them as they are resolved,
// merged where both exist.
#pragma once

#include <filesystem>
#include <optional>

#include "lucent/platform.h"

namespace paintedwall::config {

struct Locations {
    std::filesystem::path configDir;
    std::filesystem::path dataDir;
    std::filesystem::path cacheDir;
    std::filesystem::path runtimeDir;
    std::filesystem::path stateDir;

    /// The five directories for `environment`. Throws std::runtime_error naming the one the
    /// environment leaves unresolved (no HOME, for instance).
    [[nodiscard]] static Locations resolve(const lucent::platform::Environment& environment);
    /// The same directories under the former name; nothing where they cannot be resolved or are
    /// these (Android).
    [[nodiscard]] static std::optional<Locations>
    resolveFormer(const lucent::platform::Environment& environment);

    /// Moves what `former`'s config, data, cache and state directories hold into these: a whole
    /// directory where this one is not there yet, else each entry this one lacks, merging the
    /// folders both have; what is here wins. Per-login runtime files are left.
    void adopt(const Locations& former) const;
};

} // namespace paintedwall::config
