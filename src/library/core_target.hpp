// core_target — the libretro builds this Painted Wall runs: the buildbot's nightly folder for its
// OS and CPU, the cores' library suffix there and the build's name. One value per build, from the
// target CMakeLists.txt names (`PAINTEDWALL_CORE_BUILDBOT_FOLDER`,
// `PAINTEDWALL_CORE_LIBRARY_SUFFIX`, `PAINTEDWALL_CORE_BUILD`).
#pragma once

#include <string_view>

namespace paintedwall::library::roms {

struct CoreTarget {
    /// The buildbot folder shipped cores are downloaded from, ending in /.
    std::string_view buildbotFolder;
    /// A core's library suffix: ".so", ".dll", ".dylib" or Android's "_android.so".
    std::string_view librarySuffix;
    /// The OS and CPU built for, as a catalog core release names its assets: "linux-x86_64",
    /// "windows-x86_64", "macos-arm64", "android-arm64-v8a" or "android-x86_64".
    std::string_view build;
};

inline constexpr CoreTarget coreTarget{
    .buildbotFolder = PAINTEDWALL_CORE_BUILDBOT_FOLDER,
    .librarySuffix = PAINTEDWALL_CORE_LIBRARY_SUFFIX,
    .build = PAINTEDWALL_CORE_BUILD,
};

} // namespace paintedwall::library::roms
