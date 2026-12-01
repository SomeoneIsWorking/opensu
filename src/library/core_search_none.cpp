#include "libretro_cores.hpp"

namespace paintedwall::library::roms {

CoreSearch CoreSearch::standard(const std::filesystem::path& /*home*/,
                                const std::filesystem::path& dataDir) {
    return CoreSearch{DownloadedCores::under(dataDir).root(), {}, {}};
}

} // namespace paintedwall::library::roms
