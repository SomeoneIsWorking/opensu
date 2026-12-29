#include "portal_frontend.hpp"

#include <fstream>
#include <string_view>

namespace opensu::session {
namespace {

namespace fs = std::filesystem;

constexpr const char* serviceFile = "dbus-1/services/org.freedesktop.portal.Desktop.service";

KeptProgram::Options programOf(const PortalFrontend::Options& options) {
    std::string dirs = options.configuration.string();
    for (const fs::path& dir : options.dataDirs) {
        dirs += ":" + dir.string();
    }
    KeptProgram::Options out{.name = "the desktop portal",
                             .program = options.program,
                             .arguments = {},
                             .environment = {"XDG_CURRENT_DESKTOP=opensu", "XDG_DATA_DIRS=" + dirs},
                             .group = options.group,
                             .containment = options.containment,
                             .output = options.output};
    if (options.replaces) {
        out.arguments.emplace_back("--replace");
    }
    return out;
}

} // namespace

fs::path installedPortal(const std::vector<fs::path>& dataDirs) {
    constexpr std::string_view key = "Exec=";
    for (const fs::path& dir : dataDirs) {
        std::ifstream file{dir / serviceFile};
        for (std::string line; std::getline(file, line);) {
            if (line.starts_with(key)) {
                return line.substr(key.size(), line.find(' ') - key.size());
            }
        }
    }
    return {};
}

PortalFrontend::PortalFrontend(const Options& options) : kept_{programOf(options)} {
}

} // namespace opensu::session
