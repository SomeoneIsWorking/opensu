// Command opensu-input-method is openSU's on-screen keyboard as the compositor's input method
// (keyboard_panel.hpp); KWin starts it as the program `kwinrc` [Wayland] InputMethod names.
#include <cstdio>
#include <exception>
#include <memory>
#include <string_view>

#include "config/config.hpp"
#include "keyboard_panel.hpp"
#include "lucent/log.h"
#include "settings/keyboard_setting.hpp"
#include "theme/interface_themes.hpp"

namespace {

constexpr std::string_view usage =
    "usage: opensu-input-method [--theme ID]\n"
    "\n" OPENSU_DISPLAY_NAME "'s on-screen keyboard as the Wayland compositor's input method\n"
    "(input-method-unstable-v1): KWin starts it as its input method, e.g.\n"
    "kwin_wayland --inputmethod opensu-input-method. It shows the keyboard in the style "
    "of\n" OPENSU_DISPLAY_NAME
    "'s keyboard setting and types into the focused field with the pads,\n"
    "touch and the mouse.\n"
    "\n"
    "  --theme ID  draw in the colours of the interface theme ID (a folder of\n"
    "              interface-themes, such as glass-dark); Glass without it\n"
    "\n"
    "Exit status: 0 when the compositor ends it, 1 when it is not started as an input method\n"
    "or its arguments are wrong. SIGTERM ends it at once.\n";

} // namespace

int main(int argc, char** argv) try {
    std::string_view themeId;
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
        std::fwrite(usage.data(), 1, usage.size(), stderr);
        return 1;
    }
    const opensu::config::Config config = opensu::config::read();
    const opensu::input::KeyboardStyle style =
        opensu::settings::readKeyboardStyle(config.configDir / opensu::settings::settingsFile);
    const opensu::theme::InterfaceThemes themes{config.assetsDir / "interface-themes",
                                                config.dataDir / "interface-themes"};
    const std::shared_ptr<const opensu::theme::InterfaceTheme> theme =
        themes.openOrDefault(themeId);
    lucent::info("input-method", "drawn in the interface theme {}", theme->name);
    opensu::input_method::InputMethodLink link;
    opensu::input_method::KeyboardPanel panel{link, style, theme->palette, config.assetsDir};
    panel.run();
    return 0;
} catch (const std::exception& error) {
    lucent::error("input-method", "{}", error.what());
    return 1;
}
