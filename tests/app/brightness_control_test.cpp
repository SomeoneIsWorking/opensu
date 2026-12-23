// Brightness through the backlight: absent without a device, stepped and clamped with one.
#include <chrono>
#include <cstdio>
#include <optional>

#include "brightness_control.hpp"
#include "host_fakes.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;

void withoutABacklightThereIsNoBrightness() {
    app::BrightnessControl control{nullptr};
    expect(!control.available() && !control.percent(), "nothing to read");
    expect(!control.set(30).empty() && !control.step(5).empty(), "changes are refused");
}

void stepsAndClamps() {
    test::FakeBacklight backlight;
    app::BrightnessControl control{&backlight};
    expect(control.available() && control.percent() == 50, "reads the level");
    expect(control.step(app::brightnessStep).empty() && backlight.level == 55, "steps up");
    expect(control.step(-100).empty() && backlight.level >= 1, "never goes fully dark");
    expect(control.step(500).empty() && backlight.level == 100, "tops out at 100");
}

void aChangeMadeElsewhereIsTold() {
    test::FakeBacklight backlight;
    app::BrightnessControl control{&backlight};
    int told = 0;
    const observe::Subscription watching =
        control.observed().subscribe([&told](const std::optional<int>&) {
            ++told;
        });
    const auto start = std::chrono::steady_clock::now();
    control.poll(start);
    expect(told == 0, "the same level tells nobody");
    backlight.level = 20;
    control.poll(start + app::brightnessPollInterval / 2);
    expect(told == 0, "not looked for before the interval");
    control.poll(start + app::brightnessPollInterval);
    expect(told == 1 && control.percent() == 20, "the desktop's change is told once");
    expect(control.set(35).empty() && told == 2, "and so is openSU's own");
}

} // namespace

int main() try {
    withoutABacklightThereIsNoBrightness();
    stepsAndClamps();
    aChangeMadeElsewhereIsTold();
    std::printf("brightness_control: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
