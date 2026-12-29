// Command opensu-input-method is openSU's on-screen keyboard as the compositor's input method
// (keyboard_panel.hpp); KWin starts it as the program `kwinrc` [Wayland] InputMethod names.
#include <cstdio>
#include <exception>
#include <memory>
#include <optional>
#include <string_view>

#include "config/config.hpp"
#include "keyboard_panel.hpp"
#include "lucent/log.h"
#include "settings/keyboard_setting.hpp"
#include "theme/interface_themes.hpp"

namespace {

constexpr std::string_view usage =
    "usage: opensu-input-method [--theme ID] [--side light|dark]\n"
    "\n" OPENSU_DISPLAY_NAME "'s on-screen keyboard as the Wayland compositor's input method\n"
    "(input-method-unstable-v1): KWin starts it as its input method, e.g.\n"
    "kwin_wayland --inputmethod opensu-input-method. It shows the keyboard in the style and\n"
    "size of " OPENSU_DISPLAY_NAME "'s settings and types into the focused field with the pads,\n"
    "touch and the mouse. R3 on it opens its settings, kept in the same settings file.\n"
    "\n"
    "  --theme ID  draw in the colours of the interface theme ID (a folder of\n"
    "              interface-themes, such as glass); Backlit without it. The id a light or\n"
    "              dark theme had of its own, such as glass-dark, still names that side\n"
    "  --side SIDE the theme's light or dark side, where it has two; without it the side\n"
    "              the id stands for, else dark\n"
    "\n"
    "Exit status: 0 when the compositor ends it, 1 when it is not started as an input method\n"
    "or its arguments are wrong. SIGTERM ends it at once.\n";

} // namespace

int main(int argc, char** argv) try {
    std::string_view themeId;
    std::optional<opensu::theme::Side> side;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg{argv[i]};
        if (arg == "--help" || arg == "-h") {
            std::fwrite(usage.data(), 1, usage.size(), stdout);
            return 0;
        }
        if (arg == "--theme" && i + 1 < argc) {
            themeId = argv[++i];
            continue;
        }
        if (arg == "--side" && i + 1 < argc) {
            const std::string_view named{argv[++i]};
            if (named == "light" || named == "dark") {
                side = named == "dark" ? opensu::theme::Side::Dark : opensu::theme::Side::Light;
                continue;
            }
        }
        std::fwrite(usage.data(), 1, usage.size(), stderr);
        return 1;
    }
    const opensu::config::Config config = opensu::config::read();
    const opensu::theme::InterfaceThemes themes{config.assetsDir / "interface-themes",
                                                config.dataDir / "interface-themes"};
    const std::shared_ptr<const opensu::theme::InterfaceTheme> theme =
        themes.openOrDefault(themes.choiceOf(themeId, side));
    lucent::info("input-method", "drawn in the interface theme {}", theme->name);
    opensu::input_method::InputMethodLink link;
    opensu::input_method::KeyboardPanel panel{
        link, config.configDir / opensu::settings::settingsFile, theme->palette, config.assetsDir};
    panel.run();
    return 0;
} catch (const std::exception& error) {
    lucent::error("input-method", "{}", error.what());
    return 1;
}
