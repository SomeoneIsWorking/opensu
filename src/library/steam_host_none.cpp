#include "steam_host.hpp"

namespace paintedwall::library::steam {

std::vector<std::filesystem::path> standardRoots(const std::filesystem::path& /*home*/) {
    return {};
}

std::string processHint(const std::string& /*appId*/, const std::string& /*installDir*/) {
    return {};
}

} // namespace paintedwall::library::steam
