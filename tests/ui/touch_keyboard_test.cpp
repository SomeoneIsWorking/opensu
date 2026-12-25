// The keyboard for fingers over a game: what its keys type, sliding and fast typing, Shift,
// repeats, its handle, and that its layouts stay in the room at every size and in every language.
#include "touch_keyboard.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu::ui;
using namespace std::chrono_literals;
using opensu::input::KeyboardLanguage;
using opensu::test::expect;
using opensu::touch::Finger;

struct Rig {
    TouchKeyboard keyboard;
    TouchKeyboard::Clock::time_point now{};
    std::string typed;

    explicit Rig(KeyboardLanguage language = KeyboardLanguage::English) {
        keyboard.setRoom({0.0F, 0.0F, 2728.0F, 1264.0F}, 2.6F);
        keyboard.setSystemKeyboard(true);
        keyboard.setChoice({}, language);
        keyboard.open();
    }
    [[nodiscard]] Rect at(TouchKey key, std::string_view letter = {}) const {
        const TouchKeyboardLayout layout = keyboard.layout();
        const auto found = std::ranges::find_if(layout.keys, [&](const TouchKeyPlace& place) {
            return place.key == key && place.plain == letter;
        });
        expect(found != layout.keys.end(), "the key is on the keyboard");
        return found->at;
    }
    std::vector<TouchPress> finger(std::uint64_t id, Finger::Phase phase, const Rect& on) {
        const Finger moved{.id = id, .x = on.centreX(), .y = on.centreY(), .phase = phase};
        std::vector<TouchPress> pressed = keyboard.follow({&moved, 1}, now);
        for (const TouchPress& press : pressed) {
            typed += press.typed;
        }
        return pressed;
    }
    void tap(TouchKey key, std::string_view letter = {}) {
        const Rect on = at(key, letter);
        finger(1, Finger::Phase::Down, on);
        finger(1, Finger::Phase::Up, on);
    }
};

void turkishNamesAreTyped() {
    Rig rig{KeyboardLanguage::Turkish};
    rig.tap(TouchKey::Shift);
    rig.tap(TouchKey::Character, "i");
    for (const std::string_view letter : {"s", "ı", "ş", "ğ", "ü", "ö", "ç"}) {
        rig.tap(TouchKey::Character, letter);
    }
    expect(rig.typed == "İsışğüöç", "a Turkish name, its capital from one press of Shift");
    rig.tap(TouchKey::Page);
    rig.tap(TouchKey::Character, "7");
    rig.tap(TouchKey::Page);
    rig.tap(TouchKey::Space);
    expect(rig.typed == "İsışğüöç7 ", "digits are a page away");
}

void shiftLocks() {
    Rig rig;
    rig.tap(TouchKey::Shift);
    rig.now += 100ms;
    rig.tap(TouchKey::Shift);
    expect(rig.keyboard.shift() == TouchKeyboard::Shift::Locked, "two quick presses lock Shift");
    rig.tap(TouchKey::Character, "a");
    rig.tap(TouchKey::Character, "b");
    rig.now += 1s;
    rig.tap(TouchKey::Shift);
    rig.tap(TouchKey::Character, "c");
    expect(rig.typed == "ABc", "until it is pressed again");
}

void aSlipIsPutRight() {
    Rig rig;
    rig.finger(1, Finger::Phase::Down, rig.at(TouchKey::Character, "q"));
    expect(rig.typed.empty(), "a letter waits for its finger to lift");
    rig.finger(1, Finger::Phase::Move, rig.at(TouchKey::Character, "w"));
    rig.finger(1, Finger::Phase::Up, rig.at(TouchKey::Character, "w"));
    expect(rig.typed == "w", "and is the one it lifts from");
    rig.finger(1, Finger::Phase::Down, rig.at(TouchKey::Character, "a"));
    rig.finger(2, Finger::Phase::Down, rig.at(TouchKey::Character, "b"));
    rig.finger(1, Finger::Phase::Up, rig.at(TouchKey::Character, "a"));
    rig.finger(2, Finger::Phase::Up, rig.at(TouchKey::Character, "b"));
    expect(rig.typed == "wab", "two thumbs type in the order they landed");
}

void backspaceRepeats() {
    Rig rig;
    const Rect key = rig.at(TouchKey::Backspace);
    std::size_t erased = rig.finger(1, Finger::Phase::Down, key).size();
    expect(erased == 1 && rig.keyboard.moving(), "Backspace acts at once");
    rig.now += TouchKeyboard::repeatDelay;
    erased += rig.keyboard.follow({}, rig.now).size();
    rig.now += TouchKeyboard::repeatStep;
    erased += rig.keyboard.follow({}, rig.now).size();
    rig.finger(1, Finger::Phase::Up, key);
    rig.now += 1s;
    erased += rig.keyboard.follow({}, rig.now).size();
    expect(erased == 3 && !rig.keyboard.moving(), "and again while held, then never");
}

void theHandleMovesIt() {
    Rig rig;
    const Rect handle = rig.at(TouchKey::Handle);
    rig.finger(1, Finger::Phase::Down, handle);
    const Rect high{handle.x, handle.y - 700.0F, handle.width, handle.height};
    rig.finger(1, Finger::Phase::Move, high);
    expect(rig.keyboard.layout().panel.y < 200.0F, "it follows the finger");
    rig.finger(1, Finger::Phase::Up, high);
    expect(rig.keyboard.top() && rig.keyboard.layout().panel.y == 0.0F, "and stays at the top");
    rig.keyboard.close();
    rig.keyboard.open();
    expect(rig.keyboard.top(), "also the next time");
    rig.keyboard.open(false);
    expect(!rig.keyboard.top(), "unless the text is there");
}

void itsOwnKeysChangeIt() {
    Rig rig;
    rig.tap(TouchKey::Settings);
    rig.tap(TouchKey::Fainter);
    rig.tap(TouchKey::Larger);
    rig.tap(TouchKey::Language);
    const opensu::input::KeyboardChoice& now = rig.keyboard.choice();
    expect(now.seeThrough == opensu::input::defaultSeeThrough + opensu::input::seeThroughStep &&
               now.size == opensu::input::defaultKeyboardSize + opensu::input::keyboardSizeStep &&
               now.language == KeyboardLanguage::Turkish,
           "its settings and language key change what it shows");
}

void layoutsFit() {
    for (const Rect room : {Rect{0.0F, 0.0F, 2728.0F, 1264.0F}, Rect{0.0F, 0.0F, 1920.0F, 1080.0F},
                            Rect{0.0F, 0.0F, 1280.0F, 800.0F}, Rect{0.0F, 0.0F, 800.0F, 480.0F}}) {
        for (const KeyboardLanguage language : opensu::input::allKeyboardLanguages) {
            for (const int size : {opensu::input::minKeyboardSize, 100, 300}) {
                TouchKeyboard keyboard;
                keyboard.setRoom(room, 2.0F);
                keyboard.setChoice({.size = size}, language);
                keyboard.open();
                const TouchKeyboardLayout layout = keyboard.layout();
                expect(layout.panel.x >= 0.0F && layout.panel.right() <= room.width + 0.5F &&
                           layout.panel.y >= room.height * 0.3F &&
                           layout.panel.bottom() <= room.height + 0.5F,
                       "it leaves the game's upper part alone");
                for (const TouchKeyPlace& key : layout.keys) {
                    expect(key.at.width > 0.0F && key.at.x >= layout.panel.x &&
                               key.at.right() <= layout.panel.right() + 0.5F &&
                               key.at.bottom() <= layout.panel.bottom() + 0.5F,
                           "with every key on it");
                }
            }
        }
    }
}

} // namespace

int main() try {
    turkishNamesAreTyped();
    shiftLocks();
    aSlipIsPutRight();
    backspaceRepeats();
    theHandleMovesIt();
    itsOwnKeysChangeIt();
    layoutsFit();
    std::printf("touch_keyboard: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
