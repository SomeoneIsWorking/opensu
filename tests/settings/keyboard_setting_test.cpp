// The keyboard style read from settings.json alone, as opensu-input-method reads it: each style by
// its spelling, the daisy wheel for a file, key or spelling that names none, and the same answer
// through the shell's whole settings.
#include "settings/keyboard_setting.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "settings/settings.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::input::KeyboardStyle;
using opensu::settings::readKeyboardStyle;
using opensu::test::expect;

fs::path settingsWith(const std::string& name, const std::string& text) {
    const fs::path dir = fs::path{OPENSU_TEST_SCRATCH} / "keyboard_setting" / name;
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream{dir / opensu::settings::settingsFile} << text;
    return dir / opensu::settings::settingsFile;
}

void readsEachStyle() {
    const fs::path regular = settingsWith("regular", R"({"keyboard": "regular", "iconSize": 3})");
    expect(readKeyboardStyle(regular) == KeyboardStyle::Regular, "regular is read");
    expect(opensu::settings::Store{regular}.load().keyboardStyle == KeyboardStyle::Regular,
           "and the shell's settings read the same");
    const fs::path wheel = settingsWith("wheel", R"({"keyboard": "daisy"})");
    expect(readKeyboardStyle(wheel) == KeyboardStyle::DaisyWheel, "the daisy wheel is read");
}

void fallsBackToTheDaisyWheel() {
    expect(readKeyboardStyle(settingsWith("none", "{}")) == KeyboardStyle::DaisyWheel,
           "a file without the key is the daisy wheel");
    expect(readKeyboardStyle(settingsWith("bad", R"({"keyboard": "dvorak"})")) ==
               KeyboardStyle::DaisyWheel,
           "a spelling that is no style is the daisy wheel");
    expect(readKeyboardStyle(settingsWith("number", R"({"keyboard": 2})")) ==
               KeyboardStyle::DaisyWheel,
           "so is a value that is not text");
    expect(readKeyboardStyle(settingsWith("broken", "{")) == KeyboardStyle::DaisyWheel,
           "and a damaged file");
    expect(readKeyboardStyle(fs::path{OPENSU_TEST_SCRATCH} / "keyboard_setting" / "missing.json") ==
               KeyboardStyle::DaisyWheel,
           "and no file");
}

} // namespace

int main() try {
    readsEachStyle();
    fallsBackToTheDaisyWheel();
    std::printf("keyboard_setting: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
