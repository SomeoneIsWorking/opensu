// The kernel's DRM connectors under /sys/class/drm: `card<N>-<type>-<M>` with `status` and `edid`.
#include "panel.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace opensu::display {
namespace {

namespace fs = std::filesystem;

bool builtIn(const std::string& connector) {
    const std::string type = connector.substr(connector.find('-') + 1);
    return type.starts_with("eDP") || type.starts_with("LVDS") || type.starts_with("DSI");
}

bool connected(const fs::path& connector) {
    std::ifstream status{connector / "status"};
    std::string state;
    return (status >> state) && state == "connected";
}

bool enabled(const fs::path& connector) {
    std::ifstream status{connector / "enabled"};
    std::string state;
    return (status >> state) && state == "enabled";
}

std::vector<std::uint8_t> edidOf(const fs::path& connector) {
    std::ifstream file{connector / "edid", std::ios::binary};
    const std::vector<char> raw{std::istreambuf_iterator<char>{file},
                                std::istreambuf_iterator<char>{}};
    return {raw.begin(), raw.end()};
}

} // namespace

std::optional<DrmScreen> shownScreen() {
    return shownScreenOf("/sys/class/drm");
}

std::optional<DrmScreen> shownScreenOf(const fs::path& drm) {
    std::error_code failure;
    std::vector<std::string> names;
    for (const fs::directory_entry& entry : fs::directory_iterator{drm, failure}) {
        const std::string name = entry.path().filename().string();
        if (name.starts_with("card") && name.find('-') != std::string::npos &&
            connected(entry.path())) {
            names.push_back(name);
        }
    }
    std::sort(names.begin(), names.end());
    std::stable_partition(names.begin(), names.end(), [](const std::string& name) {
        return !builtIn(name);
    });
    // Every screen reads disabled while openSU's is blanked.
    std::stable_partition(names.begin(), names.end(), [&drm](const std::string& name) {
        return enabled(drm / name);
    });
    if (names.empty()) {
        return std::nullopt;
    }
    const std::string& name = names.front();
    const fs::path card = drm / name.substr(0, name.find('-'));
    const std::vector<std::uint8_t> edid = edidOf(drm / name);
    return DrmScreen{.connector = name.substr(name.find('-') + 1),
                     .monitorName = monitorNameOf(edid),
                     .identity = screenIdentityOf(edid),
                     .gpu = fs::canonical(card / "device", failure).filename().string(),
                     .panel = panelOf(edid, builtIn(name)),
                     .hdmiPort = hdmiPortOf(edid)};
}

} // namespace opensu::display
