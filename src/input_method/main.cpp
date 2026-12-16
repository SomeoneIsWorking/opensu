// Command opensu-input-method is openSU's on-screen keyboard as the compositor's input method
// (keyboard_panel.hpp); KWin starts it as the program `kwinrc` [Wayland] InputMethod names.
#include <cstdio>
#include <exception>
#include <string_view>

#include "config/config.hpp"
#include "keyboard_panel.hpp"
#include "lucent/log.h"
#include "settings/keyboard_setting.hpp"

namespace {

constexpr std::string_view usage =
    "usage: opensu-input-method\n"
    "\n" OPENSU_DISPLAY_NAME "'s on-screen keyboard as the Wayland compositor's input method\n"
    "(input-method-unstable-v1): KWin starts it as its input method, e.g.\n"
    "kwin_wayland --inputmethod opensu-input-method. It shows the keyboard in the style "
    "of\n" OPENSU_DISPLAY_NAME
    "'s keyboard setting and types into the focused field with the pads,\n"
    "touch and the mouse.\n"
    "\n"
    "Exit status: 0 when the compositor ends it, 1 when it is not started as an input method.\n"
    "SIGTERM ends it at once.\n";

} // namespace

int main(int argc, char** argv) try {
    if (argc > 1) {
        const std::string_view arg{argv[1]};
        const bool help = arg == "--help" || arg == "-h";
        std::fwrite(usage.data(), 1, usage.size(), help ? stdout : stderr);
        return help ? 0 : 1;
    }
    const opensu::config::Config config = opensu::config::read();
    const opensu::input::KeyboardStyle style =
        opensu::settings::readKeyboardStyle(config.configDir / opensu::settings::settingsFile);
    opensu::input_method::InputMethodLink link;
    opensu::input_method::KeyboardPanel panel{link, style, config.assetsDir};
    panel.run();
    return 0;
} catch (const std::exception& error) {
    lucent::error("input-method", "{}", error.what());
    return 1;
}
