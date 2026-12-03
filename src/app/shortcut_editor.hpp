// shortcut_editor — changing an action's shortcuts on the Settings screen: the player adds a key by
// pressing it (or a pad chord by holding any button and pressing another, or by naming both),
// removes one, or puts an action's back as shipped. A combination another action has is refused
// with the reason and the editor keeps listening. Every change is saved through `Preferences`, the
// one owner of the settings file.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "chord_capture.hpp"
#include "gamepad/event.hpp"
#include "input/shortcuts.hpp"
#include "preferences.hpp"

namespace paintedwall::app {

class ShortcutEditor {
  public:
    /// The note a row shows while it listens for a chord.
    static constexpr std::string_view listeningNote =
        "Any button can be held; Esc or B alone cancels";

    /// Tells the player something; `error` marks a refusal.
    using Say = std::function<void(const std::string& text, bool error)>;

    /// `stopped` is told when it stops listening, whether it took a combination or not;
    /// `changed` after the table changed and was saved.
    ShortcutEditor(input::Shortcuts& shortcuts, Preferences& preferences, Say say,
                   std::function<void()> stopped, std::function<void()> changed)
        : shortcuts_{shortcuts}, preferences_{preferences}, say_{std::move(say)},
          stopped_{std::move(stopped)}, changed_{std::move(changed)} {
    }

    /// What a capture takes: a key (Shortcuts) or a Guide chord (Guide chords).
    enum class Listen : std::uint8_t { Key, Chord };

    /// Listens for a key or chord to add to `action`'s.
    void begin(input::Action action, Listen listen);
    [[nodiscard]] bool capturing() const noexcept {
        return target_.has_value();
    }
    [[nodiscard]] std::optional<input::Action> target() const noexcept {
        return target_;
    }
    [[nodiscard]] Listen listening() const noexcept {
        return listen_;
    }
    /// Stops listening without a change.
    void cancel();

    /// A key combination, while listening for a key; takes it if the table allows, else says why
    /// not and keeps listening.
    void captureKey(const input::Combo& combo);
    /// Pad events while listening: for a chord, the first button held then another sets it; B
    /// pressed and released alone cancels either.
    void capturePad(const std::vector<gamepad::Event>& events);

    /// Adds `chord` to `action`'s, named rather than pressed.
    void addChord(input::Action action, const input::PadChord& chord);
    void removeKey(input::Action action, const input::Combo& combo);
    void removeChord(input::Action action, const input::PadChord& chord);
    /// Puts `action`'s keys, or every action's, back as shipped; pad chords stay.
    void resetKeys(std::optional<input::Action> action = std::nullopt);
    /// Puts `action`'s pad chords, or every action's, back as shipped; keys stay.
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
    std::function<void()> stopped_;
    std::function<void()> changed_;
    std::optional<input::Action> target_;
    Listen listen_{Listen::Key};
    ChordCapture capture_;
};

} // namespace paintedwall::app
