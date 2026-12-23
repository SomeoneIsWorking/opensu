#include "shortcut_editor.hpp"

namespace opensu::app {

void ShortcutEditor::begin(input::Action action) {
    target_.set(action);
    capture_.begin();
}

void ShortcutEditor::cancel() {
    capture_.begin();
    target_.set(std::nullopt);
}

void ShortcutEditor::keep(input::Action action, const std::string& refused,
                          const std::string& what) {
    if (!refused.empty()) {
        say_(refused, true);
        return;
    }
    done(std::string{input::label(action)} + ": " + what + " added");
}

void ShortcutEditor::done(const std::string& what) {
    save();
    say_(what, false);
    cancel();
}

void ShortcutEditor::captureKey(const input::Combo& combo) {
    if (const std::optional<input::Action> action = target_.get()) {
        keep(*action, shortcuts_.addKey(*action, combo), input::describe(combo));
    }
}

void ShortcutEditor::capturePad(const std::vector<gamepad::Event>& events) {
    for (const gamepad::Event& event : events) {
        if (!capturing() || event.kind != gamepad::Event::Kind::Button) {
            continue;
        }
        // A key is wanted; B on the pad, pressed with nothing held, cancels.
        if (event.pressed && event.button == gamepad::Button::B && !capture_.holding()) {
            cancel();
        } else {
            static_cast<void>(capture_.feed(event));
        }
    }
}

void ShortcutEditor::bindChord(const input::PadChord& chord, input::Action action) {
    const std::optional<input::Action> holder = shortcuts_.actionFor(chord);
    if (holder == action) {
        return;
    }
    if (!input::takesPadChord(action)) {
        say_(std::string{input::label(action)} + " has no pad chord", true);
        return;
    }
    if (holder) {
        shortcuts_.removeChord(*holder, chord);
    }
    keep(action, shortcuts_.addChord(action, chord), input::describe(chord, back_));
}

void ShortcutEditor::removeKey(input::Action action, const input::Combo& combo) {
    shortcuts_.removeKey(action, combo);
    done(std::string{input::label(action)} + ": " + input::describe(combo) + " removed");
}

void ShortcutEditor::removeChord(input::Action action, const input::PadChord& chord) {
    shortcuts_.removeChord(action, chord);
    done(std::string{input::label(action)} + ": " + input::describe(chord, back_) + " removed");
}

void ShortcutEditor::setChordButton(gamepad::Button button) {
    if (const std::string refused = shortcuts_.setChordButton(button); !refused.empty()) {
        say_(refused, true);
        return;
    }
    done(button == gamepad::Button::None
             ? std::string{"No chord button: the global chords are off"}
             : "The global chords start from " + input::buttonLabel(button, back_));
}

void ShortcutEditor::setGesture(input::Gesture gesture, std::optional<input::Action> action) {
    if (const std::string refused = shortcuts_.setGesture(gesture, action); !refused.empty()) {
        say_(refused, true);
        return;
    }
    done(std::string{input::label(gesture)} + ": " +
         std::string{action ? input::label(*action) : "Nothing"});
}

void ShortcutEditor::resetKeys(std::optional<input::Action> action) {
    if (action) {
        shortcuts_.resetKeys(*action);
    } else {
        shortcuts_.resetKeys();
    }
    done("keys restored");
}

void ShortcutEditor::resetChords(std::optional<input::Action> action) {
    if (action) {
        shortcuts_.resetChords(*action);
    } else {
        shortcuts_.resetChords();
    }
    done("chords restored");
}

void ShortcutEditor::save() {
    preferences_.values().shortcuts = shortcuts_.overrides();
    preferences_.save();
    changed_();
}

} // namespace opensu::app
