// The on-screen keyboard read from and kept in settings.json alone, as opensu-input-method does it:
// each style by its spelling and the size, the daisy wheel at its default size for a file, key or
// value that names none, the other settings left as they are, and the same answer through the
// shell's whole settings.
#include "settings/keyboard_setting.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>

#include "settings/settings.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::input::KeyboardChoice;
using opensu::input::KeyboardStyle;
using opensu::settings::readKeyboardChoice;
using opensu::settings::Store;
using opensu::settings::writeKeyboardChoice;
using opensu::test::expect;

fs::path settingsWith(const std::string& name, const std::string& text) {
    const fs::path dir = fs::path{OPENSU_TEST_SCRATCH} / "keyboard_setting" / name;
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream{dir / opensu::settings::settingsFile} << text;
    return dir / opensu::settings::settingsFile;
}

std::string textOf(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

void readsEachStyleAndTheSize() {
    const fs::path regular =
        settingsWith("regular", R"({"keyboard": "regular", "keyboardSize": 150, "iconSize": 3})");
    const KeyboardChoice large{.style = KeyboardStyle::Regular, .size = 150};
    expect(readKeyboardChoice(regular) == large, "the regular grid and its size are read");
    expect(Store{regular}.load().keyboard == large, "and the shell's settings read the same");
    const fs::path wheel = settingsWith("wheel", R"({"keyboard": "daisy"})");
    expect(readKeyboardChoice(wheel) == KeyboardChoice{},
           "a file from before the size has the daisy wheel at its default size");
}

void fallsBackToTheDaisyWheel() {
    expect(readKeyboardChoice(settingsWith("none", "{}")) == KeyboardChoice{},
           "a file without the keys is the daisy wheel at its default size");
    expect(readKeyboardChoice(settingsWith("bad", R"({"keyboard": "dvorak"})")) == KeyboardChoice{},
           "a spelling that is no style is the daisy wheel");
    expect(readKeyboardChoice(settingsWith("number", R"({"keyboard": 2})")) == KeyboardChoice{},
           "so is a value that is not text");
    for (const char* size : {"5", "4000", "99999999999", "1.5", "\"big\""}) {
        expect(readKeyboardChoice(settingsWith("size", std::string{R"({"keyboardSize": )"} + size +
                                                           "}")) == KeyboardChoice{},
               "a size that is not one of the range is the default");
    }
    expect(!readKeyboardChoice(settingsWith("broken", "{")), "a damaged file names none");
    expect(!readKeyboardChoice(fs::path{OPENSU_TEST_SCRATCH} / "keyboard_setting" / "missing.json"),
           "nor does no file");
}

void keepsTheKeyboardBesideTheOtherSettings() {
    const KeyboardChoice large{.style = KeyboardStyle::Regular, .size = 180};
    std::string error;
    const fs::path file = settingsWith("kept", R"({"keyboard": "daisy", "iconSize": 3})");
    expect(writeKeyboardChoice(file, large, error), "a choice is kept");
    const opensu::settings::Settings kept = Store{file}.load();
    expect(kept.keyboard == large && kept.iconSize == 3, "and the other settings stay");
    const KeyboardChoice turkish{.language = opensu::input::KeyboardLanguage::Turkish,
                                 .seeThrough = 20};
    expect(writeKeyboardChoice(file, turkish, error) && readKeyboardChoice(file) == turkish,
           "its language and how see-through it is are kept");
    expect(writeKeyboardChoice(file, large, error) && readKeyboardChoice(file) == large,
           "and the system's language again");

    const fs::path fresh = settingsWith("fresh", "{}").parent_path() / "new" / "settings.json";
    expect(writeKeyboardChoice(fresh, large, error) && readKeyboardChoice(fresh) == large,
           "without a settings file one is made");

    const fs::path broken = settingsWith("damaged", "{");
    expect(!writeKeyboardChoice(broken, large, error) && !error.empty() && textOf(broken) == "{",
           "a damaged file is left as it is, saying so");
}

} // namespace

int main() try {
    readsEachStyleAndTheSize();
    fallsBackToTheDaisyWheel();
    keepsTheKeyboardBesideTheOtherSettings();
    std::printf("keyboard_setting: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
