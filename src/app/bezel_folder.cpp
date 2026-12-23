#include "bezel_folder.hpp"

#include <algorithm>
#include <string>
#include <system_error>
#include <tuple>

#include "lucent/log.h"

namespace opensu::app {
namespace {

namespace fs = std::filesystem;
using library::roms::ShaderPreset;

constexpr const char* extension = ".png";

/// `value` under `root`, or nothing when it would leave it: a settings file can be edited.
std::optional<fs::path> inside(std::string_view value, const fs::path& root) {
    const fs::path path = fs::path{value}.lexically_normal();
    if (root.empty() || path.empty() || path.is_absolute() || *path.begin() == "..") {
        return std::nullopt;
    }
    return root / path;
}

} // namespace

fs::path bezelRoot(const library::roms::VisualPresets& looks) {
    return looks.folder().empty() ? fs::path{} : looks.folder() / "bezels";
}

std::vector<ShaderPreset> bezelsIn(const fs::path& root) {
    std::vector<ShaderPreset> found;
    std::error_code ec;
    if (!fs::is_directory(root, ec)) {
        return found;
    }
    for (fs::recursive_directory_iterator at{root, ec}, end; !ec && at != end; at.increment(ec)) {
        if (!at->is_regular_file(ec) || at->path().extension() != extension) {
            continue;
        }
        const fs::path path = at->path().lexically_relative(root);
        found.push_back(ShaderPreset{.folder = path.parent_path().generic_string(),
                                     .path = path.generic_string(),
                                     .name = path.stem().string()});
    }
    if (ec) {
        lucent::warn("bezels", "cannot list {}: {}", root.string(), ec.message());
    }
    std::ranges::sort(found, [](const ShaderPreset& left, const ShaderPreset& right) {
        return std::tie(left.folder, left.path) < std::tie(right.folder, right.path);
    });
    return found;
}

std::optional<settings::FrameArt> bezelFor(std::string_view value, const fs::path& root,
                                           const fs::path& rom) {
    if (value.empty()) {
        return std::nullopt;
    }
    std::optional<fs::path> image = inside(value, root);
    if (image && value.ends_with('/')) {
        *image /= rom.stem().string() + extension;
    }
    std::error_code ec;
    if (!image || !fs::is_regular_file(*image, ec)) {
        lucent::info("bezels", "no overlay {} for {}", value, rom.filename().string());
        return std::nullopt;
    }
    return settings::FrameArt{.image = *image, .x = 0, .y = 0, .width = 0, .height = 0};
}

} // namespace opensu::app
