// shortcut_editor — changing the shell's shortcuts: the player adds a key by pressing it on the
// Settings screen, and gives a Guide chord its action on the mapping card (`MappingEditor`),
// removes either, or puts them back as shipped. A combination another action has is refused
// with the reason and the editor keeps listening. Every change is saved through `Preferences`, the
// one owner of the settings file.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "chord_capture.hpp"
#include "gamepad/event.hpp"
#include "input/shortcuts.hpp"
#include "observe/observable.hpp"
#include "preferences.hpp"

namespace opensu::app {

class ShortcutEditor {
  public:
    /// Tells the player something; `error` marks a refusal.
    using Say = std::function<void(const std::string& text, bool error)>;

    /// `changed` is told after the table changed and was saved.
    /// `back` names the back buttons in what it says.
    ShortcutEditor(input::Shortcuts& shortcuts, Preferences& preferences, Say say,
                   std::function<void()> changed, input::BackNames back = gamepad::namedBackButtons)
        : shortcuts_{shortcuts}, preferences_{preferences}, say_{std::move(say)},
          changed_{std::move(changed)}, back_{back} {
    }

    /// Listens for a key to add to `action`'s.
    void begin(input::Action action);
    [[nodiscard]] bool capturing() const noexcept {
        return target_.get().has_value();
    }
    /// The action it listens for a key of, nothing while it does not, to watch.
    [[nodiscard]] const observe::Observable<std::optional<input::Action>>& target() const noexcept {
        return target_;
    }
    /// Stops listening without a change.
    void cancel();

    /// A key combination, while listening; takes it if the table allows, else says why not and
    /// keeps listening.
    void captureKey(const input::Combo& combo);
    /// Pad events while listening: B pressed alone cancels.
    void capturePad(const std::vector<gamepad::Event>& events);

    /// Makes `chord` perform `action`, taking it from the action that had it.
    void bindChord(const input::PadChord& chord, input::Action action);
    void removeKey(input::Action action, const input::Combo& combo);
    void removeChord(input::Action action, const input::PadChord& chord);
    /// Makes `button` the chord button the global chords start from (`None`: none), or says why
    /// not.
    void setChordButton(gamepad::Button button);
    /// Makes `gesture` perform `action`, or nothing.
    void setGesture(input::Gesture gesture, std::optional<input::Action> action);
    /// Puts `action`'s keys, or every action's, back as shipped; pad chords stay.
    void resetKeys(std::optional<input::Action> action = std::nullopt);
    /// Puts `action`'s pad chords, or every action's and the gestures, back as shipped; keys stay.
    void resetChords(std::optional<input::Action> action = std::nullopt);

  private:
    /// Saves a change to `action`'s shortcuts, or says why `what` was refused.
    void keep(input::Action action, const std::string& refused, const std::string& what);
    /// Saves a change and says `what` happened.
    void done(const std::string& what);
    /// Saves the table and tells `changed`.
    void save();

    input::Shortcuts& shortcuts_;
    Preferences& preferences_;
    Say say_;
    std::function<void()> changed_;
    input::BackNames back_;
    observe::Observable<std::optional<input::Action>> target_;
    ChordCapture capture_;
};

} // namespace opensu::app
