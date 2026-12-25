// keyboard_pad — the on-screen keyboard as the pad's way of typing: A on a text field opens it
// (`gpu2d::ui::Navigator::setKeyboard`), and it is up exactly while the focused field is being
// edited (`gpu2d::ui::Navigator::edit`): the pad's buttons type into the field through the
// navigator's typed text, Erase, Left, Right and Submit. It closes when the field stops being
// edited (the focus leaves it, Back), and Done submits the field.
//
// The buttons press what `ui::pressButton` says (keyboard_buttons.hpp). The wheel shares its screen
// (plan keyboard-and-screen-together): with no petal picked, D-pad Up and Down move the focus off
// the field onto the screen, where the D-pad and the face buttons are the screen's own while the
// wheel stays up; pushing the stick brings the focus back to the field, which everything typed goes
// to. It closes once the field is no longer on the screen on top. The grid never shares: it keeps
// every button until it closes. With a keyboard in use the field
// takes its keys and no on-screen keyboard shows; one that is up goes away once keys are used.
// While touch controls show, a field types on the system's on-screen keyboard where there is one
// (Android's), the way iiSU does; the grid is the pad's. Over a game, opened from the Guide menu or
// its chord, the same buttons type into the game in front through `GameTyping`, which keeps the
// text; the keyboard echoes it on its preview line, Start is Return and closes it, and it closes
// when a screen opens over it or the game ends. While touch controls show, a game gets the form for
// fingers (`ui::TouchKeyboard`), whose key can hand over to the system's keyboard. R3 opens its
// settings over either: they take the buttons, the left stick's directions among them, until they
// close, and the text stays.
#pragma once

#include <functional>
#include <optional>
#include <span>
#include <string>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "game_typing.hpp"
#include "gamepad/event.hpp"
#include "input/keyboard_bindings.hpp"
#include "input/last_device.hpp"
#include "touch/touch_surface.hpp"
#include "ui/keyboard_buttons.hpp"
#include "ui/on_screen_keyboard.hpp"
#include "ui/touch_keyboard.hpp"

namespace opensu::app {

/// The direction a D-pad button points; Right for any other button.
[[nodiscard]] ui::Direction directionOf(gamepad::Button button) noexcept;

class KeyboardPad {
  public:
    KeyboardPad(ui::OnScreenKeyboard& keyboard, ui::TouchKeyboard& touch,
                gpu2d::ui::Navigator& navigator, const input::LastDevice& device,
                audio::SdlSoundPlayer& sounds)
        : keyboard_{keyboard}, touch_{touch}, navigator_{navigator}, device_{device},
          sounds_{sounds} {
    }

    /// Whether the system has an on-screen keyboard; set once the window is up.
    void setSystemKeyboard(bool available) noexcept {
        systemKeyboard_ = available;
        touch_.setSystemKeyboard(available);
    }
    /// Starts editing the focused field. With a keyboard in use, on its keys alone; while touch
    /// controls show, on the system's keyboard, or where there is none on the regular grid a
    /// finger taps; otherwise on the grid in the chosen style.
    void open();
    /// Opens the keyboard over the running game, typing into it through `game`; the form for
    /// fingers off the text, where `textLow` says in which half of the screen it is.
    void openOverGame(GameTyping& game, std::optional<bool> textLow = {});
    void close();
    /// Calls `dismissed` when B closes it on a field; Done and the focus leaving do not.
    void onDismissed(std::function<void()> dismissed) {
        dismissed_ = std::move(dismissed);
    }
    /// Calls `opening` before the keyboard opens, which may still choose its style and size.
    void onOpening(std::function<void()> opening) {
        opening_ = std::move(opening);
    }
    /// Calls `chosen` when its settings change its size or style.
    void onChosen(std::function<void(const input::KeyboardChoice&)> chosen) {
        chosen_ = std::move(chosen);
    }
    /// Whether it is up over a game, typing into it.
    [[nodiscard]] bool overGame() const noexcept {
        return game_ != nullptr;
    }
    /// Whether openSU's own keyboard is up and takes the pad's buttons.
    [[nodiscard]] bool isOpen() const noexcept {
        return keyboard_.isOpen();
    }
    /// Whether the focus is on what it types into: the field it opened on, or a game.
    [[nodiscard]] bool onField() const;
    /// Whether only the grid can be typed on: with a finger, or a remote, which has no stick.
    [[nodiscard]] bool gridOnly() const;
    /// Whether the field is typed into on the system's keyboard now.
    [[nodiscard]] bool systemTyping() const noexcept {
        return systemTyping_;
    }
    /// Closes the keyboard once the focused field is not being edited or a keyboard is in use, or
    /// over a game once a screen opens over it or no game is running (`inGame`). Each frame.
    void follow(bool inGame);

    /// A pad button while it is up.
    void act(gamepad::Button button);
    /// A press on `part` of its settings while it is up.
    void press(ui::KeyboardSettingsPart part);
    /// Types `typed` into the field, or the game it is up over, as its own keys do.
    void type(const std::string& typed);
    /// What the system's keyboard typed into the game it is up over.
    void typeOverGame(const input::TextInput& typed);
    /// The fingers on the window since the last call, some of them on the form for fingers.
    void fingers(std::span<const touch::Finger> fingers, ui::TouchKeyboard::Clock::time_point now);
    /// Whether the left stick picks petals now: the wheel is up without its settings.
    [[nodiscard]] bool takesStick() const noexcept;
    /// A left stick direction held or let go.
    void stick(ui::Direction direction, bool held);

  private:
    /// Sends what a key press asked for to the field.
    void apply(const ui::KeyPress& press);
    void erase();
    /// What a key of the form for fingers does.
    void touched(const ui::TouchPress& press);
    /// Sounds what `press` did to the settings, and tells whoever keeps what they changed.
    void settle(const ui::ButtonPress& press);
    /// B: closes the keyboard, and tells whoever asked on a field.
    void dismiss();
    /// Done: closes the keyboard and submits the field.
    void done();
    /// The caret a character left or right; reports whether it moved.
    bool caret(bool left);
    /// The wheel's buttons with no petal picked while the screen has the focus.
    void onScreen(gamepad::Button button);
    /// Puts the focus back on the field, editing it, when it is on the screen.
    void toField();
    /// Whether the focused field, or over a game the preview line, holds nothing.
    [[nodiscard]] bool fieldEmpty() const;

    ui::OnScreenKeyboard& keyboard_;
    ui::TouchKeyboard& touch_;
    gpu2d::ui::Navigator& navigator_;
    const input::LastDevice& device_;
    audio::SdlSoundPlayer& sounds_;
    bool systemKeyboard_{false};
    bool systemTyping_{false};
    /// What it types into while it is up over a game.
    GameTyping* game_{};
    /// The field it opened on, which it types into.
    std::string field_;
    std::function<void()> dismissed_;
    std::function<void()> opening_;
    std::function<void(const input::KeyboardChoice&)> chosen_;
};

} // namespace opensu::app
