#include "keyboard_pad.hpp"

#include <array>
#include <optional>
#include <string>
#include <utility>

#include "gpu2d/ui/widgets.hpp"
#include "lucent/log.h"
#include "ui/interface_input.hpp"

namespace opensu::app {
ui::Direction directionOf(gamepad::Button button) noexcept {
    switch (button) {
    case gamepad::Button::Up:
        return ui::Direction::Up;
    case gamepad::Button::Down:
        return ui::Direction::Down;
    case gamepad::Button::Left:
        return ui::Direction::Left;
    default:
        return ui::Direction::Right;
    }
}

void KeyboardPad::open() {
    if (keyboard_.isOpen() || touch_.isOpen() || systemTyping_) {
        return;
    }
    field_ = navigator_.focused();
    if (device_.current() == input::Device::KeyboardMouse) {
        navigator_.edit(true);
        return;
    }
    if (opening_) {
        opening_();
    }
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    if (navigator_.touch() && systemKeyboard_) {
        systemTyping_ = true;
    } else {
        keyboard_.open(gridOnly());
    }
    navigator_.edit(true);
}

void KeyboardPad::openOverGame(GameTyping& game, std::optional<bool> textLow) {
    if (keyboard_.isOpen() || touch_.isOpen() || systemTyping_) {
        return;
    }
    if (opening_) {
        opening_();
    }
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    game_ = &game;
    if (navigator_.touch()) {
        touch_.open(textLow);
    } else {
        keyboard_.openOverGame(gridOnly());
    }
}

void KeyboardPad::close() {
    if (!keyboard_.isOpen() && !touch_.isOpen() && !systemTyping_) {
        return;
    }
    // input-sound.md 3.4 Close: the player dismisses a panel.
    sounds_.play(audio::Effect::Close);
    keyboard_.close();
    touch_.close();
    systemTyping_ = false;
    if (game_ != nullptr) {
        game_ = nullptr;
        return;
    }
    navigator_.edit(false);
}

void KeyboardPad::follow(bool inGame) {
    if (game_ != nullptr) {
        if (navigator_.active() || !inGame) {
            close();
        }
        return;
    }
    // The wheel stays up while the focus is on the screen beside its field.
    const bool sharing = keyboard_.isOpen() &&
                         keyboard_.style() == input::KeyboardStyle::DaisyWheel && !onField() &&
                         navigator_.find(field_) != nullptr;
    if ((!navigator_.editing() && !sharing) || device_.current() == input::Device::KeyboardMouse) {
        keyboard_.close();
        systemTyping_ = false;
    }
    keyboard_.lend(keyboard_.isOpen() && !onField());
}

bool KeyboardPad::gridOnly() const {
    return navigator_.touch() || device_.current() == input::Device::Remote;
}

bool KeyboardPad::onField() const {
    return game_ != nullptr || navigator_.focused() == field_;
}

void KeyboardPad::toField() {
    if (onField()) {
        return;
    }
    navigator_.focus(field_);
    navigator_.edit(true);
    keyboard_.lend(false);
}

bool KeyboardPad::takesStick() const noexcept {
    return keyboard_.isOpen() && !keyboard_.settingsOpen() &&
           keyboard_.style() == input::KeyboardStyle::DaisyWheel;
}

void KeyboardPad::stick(ui::Direction direction, bool held) {
    if (held) {
        toField();
    }
    // input-sound.md 3.4 Navigation: a focus move.
    if (keyboard_.stick(direction, held)) {
        sounds_.play(audio::Effect::Navigation);
    }
}

bool KeyboardPad::fieldEmpty() const {
    if (game_ != nullptr) {
        return keyboard_.preview().value_or(std::string{}).empty();
    }
    const auto* field =
        dynamic_cast<const gpu2d::ui::TextField*>(navigator_.find(navigator_.focused()));
    return field == nullptr || field->text().empty();
}

void KeyboardPad::type(const std::string& typed) {
    if (typed.empty()) {
        return;
    }
    if (game_ == nullptr) {
        toField();
        navigator_.text(typed);
        return;
    }
    if (!game_->type(typed)) {
        lucent::warn("keyboard", "the game's display has no key for \"{}\"", typed);
        return;
    }
    keyboard_.echo(typed);
    touch_.echo(typed);
}

void KeyboardPad::typeOverGame(const input::TextInput& typed) {
    if (game_ == nullptr) {
        return;
    }
    type(typed.text);
    constexpr std::array<std::pair<bool input::TextInput::*, GameKey>, 7> keys{
        {{&input::TextInput::backspace, GameKey::Backspace},
         {&input::TextInput::enter, GameKey::Enter},
         {&input::TextInput::escape, GameKey::Escape},
         {&input::TextInput::up, GameKey::Up},
         {&input::TextInput::down, GameKey::Down},
         {&input::TextInput::left, GameKey::Left},
         {&input::TextInput::right, GameKey::Right}}};
    for (const auto& [pressed, key] : keys) {
        if (typed.*pressed) {
            game_->press(key);
        }
    }
}

void KeyboardPad::fingers(std::span<const touch::Finger> fingers,
                          ui::TouchKeyboard::Clock::time_point now) {
    for (const ui::TouchPress& press : touch_.follow(fingers, now)) {
        if (!touch_.isOpen()) {
            return;
        }
        touched(press);
    }
}

void KeyboardPad::touched(const ui::TouchPress& press) {
    switch (press.key) {
    case ui::TouchKey::Character:
    case ui::TouchKey::Space:
        type(press.typed);
        break;
    case ui::TouchKey::Backspace:
        erase();
        break;
    case ui::TouchKey::Enter:
        game_->press(GameKey::Enter);
        // The game took the line.
        touch_.clearTyped();
        break;
    case ui::TouchKey::Escape:
        game_->press(GameKey::Escape);
        break;
    case ui::TouchKey::Tab:
        game_->press(GameKey::Tab);
        break;
    case ui::TouchKey::Left:
        game_->press(GameKey::Left);
        break;
    case ui::TouchKey::Right:
        game_->press(GameKey::Right);
        break;
    case ui::TouchKey::Up:
        game_->press(GameKey::Up);
        break;
    case ui::TouchKey::Down:
        game_->press(GameKey::Down);
        break;
    case ui::TouchKey::System:
        touch_.close();
        systemTyping_ = true;
        break;
    case ui::TouchKey::Close:
        close();
        break;
    default:
        if (chosen_) {
            chosen_(touch_.choice());
        }
        break;
    }
}

void KeyboardPad::erase() {
    if (game_ == nullptr) {
        toField();
        navigator_.act(gpu2d::ui::Action::Erase);
        return;
    }
    game_->press(GameKey::Backspace);
    keyboard_.echoErase();
    touch_.echoErase();
}

bool KeyboardPad::caret(bool left) {
    if (game_ == nullptr) {
        return navigator_.act(left ? gpu2d::ui::Action::Left : gpu2d::ui::Action::Right);
    }
    game_->press(left ? GameKey::Left : GameKey::Right);
    return true;
}

void KeyboardPad::dismiss() {
    const bool onField = game_ == nullptr;
    close();
    if (onField && dismissed_) {
        dismissed_();
    }
}

void KeyboardPad::done() {
    if (game_ != nullptr) {
        game_->press(GameKey::Enter);
        close();
        return;
    }
    toField();
    navigator_.act(gpu2d::ui::Action::Submit);
    // A field that goes on being typed in, as a conversation's, keeps it.
    if (!navigator_.editing()) {
        close();
    }
}

void KeyboardPad::apply(const ui::KeyPress& press) {
    if (press.done) {
        done();
        return;
    }
    if (press.paste && game_ == nullptr) {
        navigator_.paste();
    }
    if (press.erase) {
        erase();
    }
    type(press.typed);
}

void KeyboardPad::act(gamepad::Button button) {
    if (button == gamepad::Button::Select && game_ != nullptr) {
        return;
    }
    const bool face = button == gamepad::Button::A || button == gamepad::Button::B ||
                      button == gamepad::Button::X || button == gamepad::Button::Y;
    const bool pad = button == gamepad::Button::Up || button == gamepad::Button::Down ||
                     button == gamepad::Button::Left || button == gamepad::Button::Right;
    if (keyboard_.style() == input::KeyboardStyle::DaisyWheel && !keyboard_.settingsOpen() &&
        game_ == nullptr && !onField() && !keyboard_.petal() && !keyboard_.pointed() &&
        (face || pad)) {
        onScreen(button);
        return;
    }
    const ui::ButtonPress press = ui::pressButton(keyboard_, button, fieldEmpty());
    if (press.moved) {
        // input-sound.md 3.4 Navigation: a focus move in a list, or the next set.
        sounds_.play(audio::Effect::Navigation);
    }
    if (press.settings || press.chosen) {
        settle(press);
        return;
    }
    if (press.clear) {
        // Y types on the keyboard, so Select stands for the field's Clear.
        toField();
        navigator_.act(gpu2d::ui::Action::Tertiary);
        return;
    }
    if (press.close) {
        dismiss();
        return;
    }
    if (press.caret) {
        // input-sound.md 3.4 Navigation: a caret move.
        if (caret(*press.caret)) {
            sounds_.play(audio::Effect::Navigation);
        }
        return;
    }
    if (press.leave) {
        // Off the field onto the screen beside it, the wheel staying up.
        if (game_ == nullptr &&
            navigator_.act(*press.leave ? gpu2d::ui::Action::Up : gpu2d::ui::Action::Down)) {
            sounds_.play(audio::Effect::Navigation);
            keyboard_.lend(!onField());
        }
        return;
    }
    apply(press.key);
}

void KeyboardPad::press(ui::KeyboardSettingsPart part) {
    settle(ui::pressSettings(keyboard_, part));
}

void KeyboardPad::settle(const ui::ButtonPress& press) {
    if (press.settings) {
        // The settings close onto what is typed into.
        toField();
        // input-sound.md 3.4 Open and Close: a panel appears, or the player dismisses it.
        sounds_.play(keyboard_.settingsOpen() ? audio::Effect::Open : audio::Effect::Close);
    }
    if (press.chosen) {
        // input-sound.md 3.4 Navigation: a step along a setting.
        sounds_.play(audio::Effect::Navigation);
        if (chosen_) {
            chosen_(keyboard_.choice());
        }
    }
}

void KeyboardPad::onScreen(gamepad::Button button) {
    const std::optional<gpu2d::ui::Action> action = ui::interfaceActionOf(button, false);
    if (!action || !navigator_.act(*action)) {
        return;
    }
    if (button == gamepad::Button::Up || button == gamepad::Button::Down ||
        button == gamepad::Button::Left || button == gamepad::Button::Right) {
        // input-sound.md 3.4 Navigation: a focus move.
        sounds_.play(audio::Effect::Navigation);
    }
    // Back on the field: it is typed into again.
    if (onField()) {
        navigator_.edit(true);
    }
    keyboard_.lend(!onField());
}

} // namespace opensu::app
