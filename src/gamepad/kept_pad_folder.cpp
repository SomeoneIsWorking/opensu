#include "kept_pad_folder.hpp"

#include <algorithm>
#include <system_error>
#include <utility>

#include "lucent/log.h"

namespace opensu::gamepad {

namespace fs = std::filesystem;

KeptPadFolder::KeptPadFolder(KeptPadPlaces places) : places_{std::move(places)} {
    std::error_code error;
    fs::create_directories(places_.folder, error);
    if (error) {
        lucent::error("gamepad", "no folder for the kept pads at {}: {}", places_.folder.string(),
                      error.message());
        return;
    }
    // A run that was killed leaves its links.
    showOnly({});
}

KeptPadFolder::~KeptPadFolder() {
    showOnly({});
}

void KeptPadFolder::show(const fs::path& node) {
    const fs::path link = places_.folder / node.filename();
    std::error_code error;
    if (fs::is_symlink(fs::symlink_status(link, error))) {
        return;
    }
    fs::create_symlink(places_.nodes / node.filename(), link, error);
    if (error) {
        lucent::error("gamepad", "cannot show the kept pad {}: {}", node.string(), error.message());
        return;
    }
    lucent::info("gamepad", "the kept pad {} is shown to Steam's games", node.string());
}

void KeptPadFolder::showOnly(const std::vector<fs::path>& nodes) {
    std::error_code error;
    std::vector<fs::path> leaving;
    for (const fs::directory_entry& entry : fs::directory_iterator{places_.folder, error}) {
        if (std::ranges::find(nodes, entry.path().filename(), &fs::path::filename) == nodes.end()) {
            leaving.push_back(entry.path());
        }
    }
    for (const fs::path& link : leaving) {
        fs::remove(link, error);
        if (error) {
            lucent::error("gamepad", "cannot hide the kept pad {}: {}", link.string(),
                          error.message());
        }
    }
    for (const fs::path& node : nodes) {
        show(node);
    }
}

} // namespace opensu::gamepad
