#include "theme_catalogue.hpp"

#include <algorithm>
#include <iterator>

#include "lucent/log.h"
#include "theme_check.hpp"
#include "theme_folders.hpp"

namespace opensu::theme {

catalogue::Kind themeKind() {
    return {.content = "themes",
            .name = "theme",
            .manifest = manifestFile,
            .filesMost = themeFilesMost,
            .bytesMost = themeBytesMost};
}

std::vector<config::InterfaceStyle> stylesOf(const catalogue::Entry& theme) {
    std::vector<config::InterfaceStyle> styles;
    std::ranges::copy_if(config::allInterfaceStyles, std::back_inserter(styles),
                         [&theme](config::InterfaceStyle style) {
                             return std::ranges::find(theme.styles, config::key(style)) !=
                                    theme.styles.end();
                         });
    return styles;
}

std::string refusalOf(const std::filesystem::path& folder, const std::string& id) {
    std::string error;
    if (openWhole(folder, id, Side::Dark, error)) {
        return {};
    }
    lucent::warn("theme", "the catalogue's {} does not open: {}", id, error);
    return "it needs a newer " OPENSU_DISPLAY_NAME;
}

} // namespace opensu::theme
