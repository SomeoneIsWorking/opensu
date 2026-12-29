#include "interface_themes.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <optional>
#include <utility>

#include "lucent/log.h"

namespace opensu::theme {
namespace {

/// The themes that were light, with a dark theme beside them, before one folder held both sides.
constexpr std::array<std::string_view, 4> formerlyLight{"glass", "channels", "marquee", "field"};

/// The theme and side the former id `name` was; nothing for another.
std::optional<ThemeChoice> formerChoice(std::string_view name) {
    if (name == "backlit-light") {
        return ThemeChoice{"backlit", Side::Light};
    }
    constexpr std::string_view dark = "-dark";
    if (name.ends_with(dark)) {
        const std::string_view theme = name.substr(0, name.size() - dark.size());
        if (std::ranges::find(formerlyLight, theme) != formerlyLight.end()) {
            return ThemeChoice{std::string{theme}, Side::Dark};
        }
    }
    return std::nullopt;
}

} // namespace

std::vector<std::shared_ptr<const InterfaceTheme>> InterfaceThemes::list(Side side) const {
    std::vector<std::shared_ptr<const InterfaceTheme>> themes;
    std::vector<ThemeFolder> folders = folders_.shipped();
    std::vector<ThemeFolder> own = folders_.user();
    folders.insert(folders.end(), std::make_move_iterator(own.begin()),
                   std::make_move_iterator(own.end()));
    for (ThemeFolder& folder : folders) {
        std::string error;
        if (std::optional<InterfaceTheme> theme =
                readTheme(folder.folder, std::move(folder.id), side, error)) {
            themes.push_back(std::make_shared<const InterfaceTheme>(std::move(*theme)));
        }
    }
    return themes;
}

ThemeChoice InterfaceThemes::choiceOf(std::string_view id, std::optional<Side> side) const {
    const std::string_view name =
        id.starts_with(userThemePrefix) ? id.substr(userThemePrefix.size()) : id;
    if (!folders_.holds(id)) {
        if (std::optional<ThemeChoice> former = formerChoice(name)) {
            former->side = side.value_or(former->side);
            return std::move(*former);
        }
    }
    const bool light = std::ranges::find(formerlyLight, name) != formerlyLight.end();
    return ThemeChoice{std::string{id}, side.value_or(light ? Side::Light : Side::Dark)};
}

std::shared_ptr<const InterfaceTheme> InterfaceThemes::open(std::string_view id, Side side,
                                                            std::string& error) const {
    std::optional<ThemeFolder> folder = folders_.folderOf(id, error);
    if (!folder) {
        return nullptr;
    }
    std::optional<InterfaceTheme> theme =
        readTheme(folder->folder, std::move(folder->id), side, error);
    return theme ? std::make_shared<const InterfaceTheme>(std::move(*theme)) : nullptr;
}

std::shared_ptr<const InterfaceTheme>
InterfaceThemes::openOrDefault(const ThemeChoice& choice) const {
    std::string error;
    if (std::shared_ptr<const InterfaceTheme> theme = open(choice.id, choice.side, error)) {
        lucent::info("theme", "interface theme {}{} from {}", theme->name,
                     !theme->side                 ? ""
                     : *theme->side == Side::Dark ? ", dark,"
                                                  : ", light,",
                     theme->folder.string());
        return theme;
    }
    lucent::warn("theme", "interface theme {}: {}; showing {}", choice.id, error,
                 defaultInterfaceTheme);
    if (std::shared_ptr<const InterfaceTheme> theme = open({}, choice.side, error)) {
        return theme;
    }
    lucent::error("theme", "the default interface theme: {}; drawing the tokens' defaults", error);
    InterfaceTheme fallback;
    fallback.id = std::string{defaultInterfaceTheme};
    fallback.name = "Glass";
    return std::make_shared<const InterfaceTheme>(std::move(fallback));
}

} // namespace opensu::theme
