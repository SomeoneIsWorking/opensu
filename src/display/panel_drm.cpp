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

constexpr const char* connectors = "/sys/class/drm";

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

Panel connectedPanel() {
    std::error_code failure;
    std::vector<std::string> names;
    for (const fs::directory_entry& entry : fs::directory_iterator{connectors, failure}) {
        const std::string name = entry.path().filename().string();
        if (name.starts_with("card") && name.find('-') != std::string::npos &&
            connected(entry.path())) {
            names.push_back(name);
        }
    }
    std::sort(names.begin(), names.end());
    std::stable_partition(names.begin(), names.end(), builtIn);
    if (names.empty()) {
        return Panel{};
    }
    return panelOf(edidOf(fs::path{connectors} / names.front()), builtIn(names.front()));
}

std::optional<DrmScreen> shownScreen() {
    std::error_code failure;
    std::vector<std::string> names;
    for (const fs::directory_entry& entry : fs::directory_iterator{connectors, failure}) {
        const std::string name = entry.path().filename().string();
        if (name.starts_with("card") && name.find('-') != std::string::npos &&
            connected(entry.path())) {
            names.push_back(name);
        }
    }
    std::sort(names.begin(), names.end());
    // A blanked screen reads disabled, so enabled only orders: external first, then enabled.
    std::stable_partition(names.begin(), names.end(), [](const std::string& name) {
        return enabled(fs::path{connectors} / name);
    });
    std::stable_partition(names.begin(), names.end(), [](const std::string& name) {
        return !builtIn(name);
    });
    if (names.empty()) {
        return std::nullopt;
    }
    const std::string& name = names.front();
    const fs::path card = fs::path{connectors} / name.substr(0, name.find('-'));
    const std::vector<std::uint8_t> edid = edidOf(fs::path{connectors} / name);
    return DrmScreen{.connector = name.substr(name.find('-') + 1),
                     .monitorName = monitorNameOf(edid),
                     .identity = screenIdentityOf(edid),
                     .gpu = fs::canonical(card / "device", failure).filename().string()};
}

} // namespace opensu::display
