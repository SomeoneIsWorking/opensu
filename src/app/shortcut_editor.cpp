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

void ShortcutEditor::keep(const std::string& refused, const std::string& what) {
    if (!refused.empty()) {
        say_(refused, true);
        return;
    }
    save();
    const std::string name{target_ ? input::label(*target_) : std::string_view{}};
    say_(name + ": " + what, false);
    cancel();
}

void ShortcutEditor::captureKey(const input::Combo& combo) {
    if (!target_ || listen_ != Listen::Key) {
        return;
    }
    keep(shortcuts_.rebind(*target_, combo), input::describe(combo));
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
            keep(shortcuts_.rebind(*target_, heard->chord), input::describe(heard->chord));
        }
    }
}

void ShortcutEditor::resetKeys() {
    shortcuts_.resetKeys();
    save();
    say_("keys restored", false);
    cancel();
}

void ShortcutEditor::resetChords() {
    shortcuts_.resetPads();
    save();
    say_("chords restored", false);
    cancel();
}

void ShortcutEditor::save() {
    preferences_.values().shortcuts = shortcuts_.overrides();
    preferences_.save();
    changed_();
}

} // namespace paintedwall::app
