#include "shortcut_editor.hpp"

namespace paintedwall::app {

void ShortcutEditor::begin(input::Action action, Listen listen) {
    target_ = action;
    listen_ = listen;
    capture_.begin();
}

void ShortcutEditor::cancel() {
    const bool was = target_.has_value();
    target_.reset();
    capture_.begin();
    if (was) {
        stopped_();
    }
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
    if (!target_ || listen_ != Listen::Key) {
        return;
    }
    keep(*target_, shortcuts_.addKey(*target_, combo), input::describe(combo));
}

void ShortcutEditor::capturePad(const std::vector<gamepad::Event>& events) {
    for (const gamepad::Event& event : events) {
        if (!target_ || event.kind != gamepad::Event::Kind::Button) {
            continue;
        }
        if (listen_ == Listen::Key || !input::takesPadChord(*target_)) {
            // A key is wanted; B on the pad cancels.
            if (event.pressed && event.button == gamepad::Button::B && !capture_.holding()) {
                cancel();
            } else {
                static_cast<void>(capture_.feed(event));
            }
            continue;
        }
        const std::optional<ChordCapture::Heard> heard = capture_.feed(event);
        if (heard && heard->cancelled) {
            cancel();
        } else if (heard) {
            keep(*target_, shortcuts_.addChord(*target_, heard->chord),
                 input::describe(heard->chord));
        }
    }
}

void ShortcutEditor::addChord(input::Action action, const input::PadChord& chord) {
    keep(action, shortcuts_.addChord(action, chord), input::describe(chord));
}

void ShortcutEditor::removeKey(input::Action action, const input::Combo& combo) {
    shortcuts_.removeKey(action, combo);
    done(std::string{input::label(action)} + ": " + input::describe(combo) + " removed");
}

void ShortcutEditor::removeChord(input::Action action, const input::PadChord& chord) {
    shortcuts_.removeChord(action, chord);
    done(std::string{input::label(action)} + ": " + input::describe(chord) + " removed");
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

} // namespace paintedwall::app
