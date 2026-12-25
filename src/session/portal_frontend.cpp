#include "portal_frontend.hpp"

#include <fstream>
#include <string_view>
#include <utility>

#include "lucent/log.h"

namespace opensu::session {
namespace {

namespace fs = std::filesystem;

constexpr const char* serviceFile = "dbus-1/services/org.freedesktop.portal.Desktop.service";
/// How often its end is looked for.
constexpr std::chrono::seconds lookEvery{1};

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

PortalFrontend::PortalFrontend(Options options)
    : options_{std::move(options)}, process_{options_.containment} {
}

bool PortalFrontend::start() {
    std::string dirs = options_.configuration.string();
    for (const fs::path& dir : options_.dataDirs) {
        dirs += ":" + dir.string();
    }
    std::vector<std::string> args;
    if (options_.replaces) {
        args.emplace_back("--replace");
    }
    std::string failure;
    if (!process_.start(options_.group, options_.program.string(), args, failure,
                        {"XDG_CURRENT_DESKTOP=opensu", "XDG_DATA_DIRS=" + dirs}, {},
                        options_.output)) {
        lucent::warn("files", "the desktop portal did not start: {}", failure);
        return false;
    }
    lucent::info("files", "programs ask {} for files, which asks openSU",
                 options_.program.string());
    return true;
}

void PortalFrontend::service(Clock::time_point now) {
    if (over_ || (looked_ && now - *looked_ < lookEvery)) {
        return;
    }
    const bool first = !looked_;
    looked_ = now;
    if (!first && process_.startedRunning()) {
        return;
    }
    if (!first && !budget_.spend(now)) {
        lucent::warn("files", "the desktop portal keeps ending; programs cannot ask for files");
        over_ = true;
        return;
    }
    if (!first) {
        // What it left behind goes before its group is used again.
        process_.stop();
    }
    over_ = !start();
}

} // namespace opensu::session
