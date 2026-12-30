// mapping_editor — the button mappings: kept in `mappings.json` (`settings::MappingStore`),
// resolved for a game as it launches (`forGame`), and edited on the mapping page over the levels it
// was opened on (a game's: All games, its console, its emulator and the game, also from Settings
// while that game plays; an emulator's: All games and the emulator; All games alone). The board
// shows what each button does in the end; the focused button's bindings panel reads as a setting's
// sheet does (`SettingSheet`): what it does for all games, then what each level overrides, its
// chords included, then Add override with a row for each binding a level has none of its own for,
// and Add chord with a row per level. A row's pick sets it at the row's level; X (its x) removes
// what the level sets, so the level under it applies again, offered back this run; Y (Off) makes
// the button or chord do nothing there. A button's or chord's output is picked
// from the page's tabbed tiles (`MappingOffer`); a chord is added by holding a button and pressing
// another (`ChordCapture`), then picking what it does. A stick is set from its click's panel (L3's
// or R3's): itself or the mouse. While Steam Input has a game, its mapping is
// refused and the page says why. The same page sets the global chords, the shell's own, active
// whatever game or level (`openGuideChords`): the chord button they start from (Guide, another,
// or none), and each board chip is the held button (the chord button unless another is chosen)
// plus that one, picked from System functions and kept through `ShortcutEditor`.
#pragma once

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "audio/sdl_sound_player.hpp"
#include "chord_capture.hpp"
#include "gamepad/event.hpp"
#include "input/button_map.hpp"
#include "input/mapping_scopes.hpp"
#include "library/emulator_choice.hpp"
#include "library/game.hpp"
#include "library/titles.hpp"
#include "mapping_binding.hpp"
#include "mapping_choices.hpp"
#include "observe/observable.hpp"
#include "settings/mapping_store.hpp"
#include "settings/setting_layers.hpp"
#include "shortcut_editor.hpp"
#include "ui/mapping_page.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class MappingEditor {
  public:
    /// An emulator a mapping can be kept for.
    struct Emulator {
        std::string id;
        std::string name;
    };

    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// The mappings or the Guide chords changed and were saved.
        std::function<void()> changed;
        /// The catalog's emulators, for Settings › Devices › Buttons and shortcuts.
        std::function<std::vector<Emulator>()> emulators;
        /// A level's name, as the bindings panel heads it: "All games", "Game Boy Advance", "mGBA",
        /// "This game".
        std::function<std::string(const settings::Layer& level)> levelName;
        /// Whether a connected controller has a gyro, which the gyro mouse needs; unset counts
        /// as yes.
        std::function<bool()> gyro{};
        /// The game being played, whose levels the Button mapping row opens over; none out of a
        /// game, or unset.
        std::function<const library::Game*()> playing{};
        /// Whether a game's mouse can be moved here (`movesGameMouse`); unset counts as yes.
        std::function<bool()> mouse{};
        /// Whether the game being played is in mouse mode (`MouseMode`), nothing out of a game;
        /// unset, Settings has no row for it.
        std::function<std::optional<bool>()> mouseMode{};
        /// Turns the mouse mode of the game being played on or off.
        std::function<void(bool on)> setMouseMode{};
    };

    /// `shell` is the shortcut table, whose chords a game chord may not take, and `shellChords`
    /// the editor that changes its Guide chords; `back` the back buttons this machine's pads
    /// have, which the page lists.
    MappingEditor(ui::MappingPage& page, settings::MappingStore store,
                  audio::SdlSoundPlayer& sounds, const input::Shortcuts& shell,
                  ShortcutEditor& shellChords, Hooks hooks,
                  std::span<const gamepad::BackButton> back = gamepad::namedBackButtons);

    [[nodiscard]] const input::MappingScopes& scopes() const noexcept {
        return scopes_;
    }
    /// The mappings as last saved, to watch.
    [[nodiscard]] const observe::Observable<input::MappingScopes>& observed() const noexcept {
        return saved_;
    }
    /// The mapping `game` plays with: none while Steam Input has it.
    [[nodiscard]] input::ButtonMap forGame(const library::Game& game) const {
        return scopes_.resolve(library::layerKeysOf(game));
    }

    /// Mappings as data a title's copies share.
    [[nodiscard]] library::KeptData keptData();
    /// Opens the page on `game`'s own mapping.
    void openGame(const library::Game& game);
    /// Opens the page on emulator `id`'s mapping.
    void openEmulator(const std::string& id, const std::string& name);
    /// Opens the page on the global mapping.
    void openGlobal();
    /// Opens the page on the Guide chords, the shell's own.
    void openGuideChords();
    /// Acts on the item `id` as A on it does: its picker, or a button's bindings panel; a row of
    /// the focused button's panel (`<kind>:button.up`, `<kind>:stick.left`, `<kind>:gyro`,
    /// `<kind>:chord.start.up`, `<kind>:withChord`, `kind` being global, system, emulator or game)
    /// acts at that level, or as `with` does: X removes, Y turns off. False when the page is closed
    /// or has no such item or row.
    bool runItem(std::string_view id, gamepad::Button with = gamepad::Button::A);
    /// Focuses the board item `id`, out of the bindings panel; false when the page has none.
    bool focusItem(std::string_view id);
    void close();
    [[nodiscard]] bool active() const noexcept {
        return page_.isOpen();
    }
    /// Whether the page is listening for a chord, which takes the pad's events whole.
    [[nodiscard]] bool capturing() const noexcept {
        return page_.isOpen() && page_.mode() == ui::MappingMode::Listening;
    }

    /// A button while the page is up and not listening.
    void act(gamepad::Button button);
    /// A press on the page, which has focused what it was on.
    void follow(ui::MappingPress pressed);
    /// The next tab of a list being picked from, round to the first.
    void nextTab();
    /// Pad events while listening: the chord, or B alone to cancel.
    void capturePad(const std::vector<gamepad::Event>& events);

    /// Settings › Devices › Buttons and shortcuts' rows: the global mapping, the page of each emulator's, the
    /// global Steam Input switch, and the mouse mode of the game being played.
    [[nodiscard]] std::vector<ui::SettingsRow> settingsRows() const;
    /// Settings › Devices › Buttons and shortcuts' Guide chords row, which opens them on the page.
    [[nodiscard]] ui::SettingsRow guideChordsRow() const;
    /// The page of each emulator's mapping, when `id` is the row that opens it.
    [[nodiscard]] std::optional<ui::SettingsCategory> settingsPage(std::string_view id) const;
    /// Whether the Settings row with `id` is one of these.
    [[nodiscard]] static bool owns(std::string_view id);
    /// Acts on Settings row `id`: `step` is 0 for A and -1 or 1 for Left and Right.
    void runSetting(const std::string& id, int step);

  private:
    /// What the page edits.
    struct Target {
        /// The levels it can set, the most specific first: the one it was opened on, then those
        /// under it.
        std::vector<settings::Layer> levels;
        std::string title;
        /// The level a pick sets, an index into `levels`: the panel row's acted on.
        std::size_t edited{0};
        /// A Steam game, whose pads Steam may read itself.
        bool steamGame{false};
        /// The Guide chords, the shell's, rather than a mapping.
        bool guideChords{false};
        /// A game of a host, which moves its mouse there.
        bool streamed{false};
    };
    /// Picking the button the chords on the board are held on.
    struct Held {
        bool operator==(const Held&) const = default;
    };
    /// Picking the button the global chords start from.
    struct ChordButtonPick {
        bool operator==(const ChordButtonPick&) const = default;
    };
    /// Picking the gyro mouse's speed.
    struct Speed {
        bool operator==(const Speed&) const = default;
    };

    void open(Target target);
    /// The level edited.
    [[nodiscard]] const settings::Layer& edited() const {
        return target_.levels[target_.edited];
    }
    /// The level edited and those under it, the most specific first.
    [[nodiscard]] std::span<const settings::Layer> inEffect() const {
        return std::span{target_.levels}.subspan(target_.edited);
    }
    /// The index in `levels` of the level of kind `word` (`kindWord`).
    [[nodiscard]] std::optional<std::size_t> levelOf(std::string_view word) const;
    /// The mapping as it applies at the level edited, the chords it takes away kept.
    [[nodiscard]] input::ButtonMap shown() const;
    /// The note line off a mapping: what the panel holds, or why nothing can change.
    [[nodiscard]] std::string note() const;
    /// What `what` does in the end and the level that sets it: "Square sends Cross, set for mGBA".
    [[nodiscard]] std::string sourceLine(const std::string& what, const std::string& does,
                                         const std::optional<settings::Layer>& from) const;
    /// The board's chips with what each button does in the end, then the strip's settings and a
    /// Clear for each level that sets anything.
    [[nodiscard]] std::vector<ui::MappingItem> items() const;
    /// `button`'s bindings panel: all games' and each level's overrides, least specific first, then
    /// the rows that add an override or a chord.
    [[nodiscard]] std::vector<ui::MappingItem> panelRows(gamepad::Button button) const;
    /// What `button`'s panel is about: its output, its stick for L3 and R3, and each chord it is in
    /// at a level, or was this run.
    [[nodiscard]] std::vector<MappingBinding> bindingsOf(gamepad::Button button) const;
    /// What level `at` sets of `bindings`, under its name.
    void addLevelRows(std::vector<ui::MappingItem>& rows,
                      const std::vector<MappingBinding>& bindings, std::size_t at) const;
    /// A row per level and binding it could override, or lost this run.
    void addOverrideRows(std::vector<ui::MappingItem>& rows,
                         const std::vector<MappingBinding>& bindings) const;
    /// Whether `binding` can be made to do nothing at level `at`, apart from removing it there.
    [[nodiscard]] bool canTurnOff(std::size_t at, const MappingBinding& binding) const;
    /// What a panel row's id starts with at `level`.
    [[nodiscard]] static std::string markOf(const settings::Layer& level);
    /// Puts the focused board button's bindings in the panel.
    void showPanel();
    /// Whether Steam Input has the game the page is on.
    [[nodiscard]] bool steamInputHasIt() const;
    void show();
    /// The Guide chords' items: a chip per button held with the one chosen, the chords on other
    /// buttons, Add chord, the held button and Restore.
    [[nodiscard]] std::vector<ui::MappingItem> guideChordItems() const;
    /// Acts on the focused item.
    void runItem(const ui::MappingItem& item);
    /// Acts on the bindings panel's focused row: the button's picker, a chord's, or listening for
    /// a partner to make a chord with the button.
    void runPanelRow();
    /// Makes the panel's focused row's level the one edited; what the row sets there, or nothing
    /// when it cannot be edited.
    std::optional<std::string_view> editPanelRow();
    /// Removes what the focused row's level sets.
    void removePanelRow();
    /// Makes the focused row's button or chord do nothing at its level.
    void turnOffPanelRow();
    /// Does `change` to the focused row's binding at its level, when the row has `offered`.
    void changePanelRow(bool ui::MappingItem::* offered,
                        void (MappingBinding::*change)(input::ButtonMap&) const);
    void runGuideChordItem(const ui::MappingItem& item);
    /// Puts up what `button` can send.
    void pickButton(gamepad::Button button);
    /// Puts up the gyro mouse's speeds.
    void pickGyroSpeed();
    /// Puts up what `stick` can do.
    void pickStick(gamepad::Stick stick);
    /// The gyro mouse's speed as the mapping shown has it: its first gyro mouse button's, else
    /// 100%.
    [[nodiscard]] int gyroSpeed() const;
    /// What the page adds about the gyro mouse when no controller connected has a gyro.
    [[nodiscard]] std::string gyroCaveat() const;
    /// Whether the mouse of the game the page is on can be moved.
    [[nodiscard]] bool movesMouse() const;
    /// What the page adds about a stick or button that is the mouse where no game's mouse can be
    /// moved.
    [[nodiscard]] std::string mouseCaveat() const;
    /// Puts up what `chord` can do, with Remove when the mapping has it.
    void pickChord(const input::PadChord& chord);
    /// What the global `chord` sends to every game, kept in the every-game mapping, or null.
    [[nodiscard]] const input::ChordOutput* sentBy(const input::PadChord& chord) const;
    /// Puts up what a global chord can do, with Remove when it does something.
    void pickShellChord(const input::PadChord& chord);
    /// Puts up `offer`, keeping what its tiles pick.
    void pick(MappingOffer offer, ui::MappingPick shown);
    /// Acts on the focused choice of the picker up.
    void choose();
    void chooseFor(const input::PadChord& chord, const MappingChoiceValue& choice);
    /// Keeps a global chord's `choice`: an action with the shell's chords, buttons and keys in the
    /// every-game mapping, never both.
    void chooseGlobal(const input::PadChord& chord, const MappingChoiceValue& choice);
    /// Keeps `chord`'s `choice` at the level edited.
    void chooseLevel(const input::PadChord& chord, const MappingChoiceValue& choice);
    /// Applies `change` to the level edited's own mapping and keeps it; says why when it is
    /// refused.
    void edit(const std::function<std::string(input::ButtonMap&)>& change);
    void save();

    ui::MappingPage& page_;
    settings::MappingStore store_;
    audio::SdlSoundPlayer& sounds_;
    const input::Shortcuts& shell_;
    ShortcutEditor& shellChords_;
    std::span<const gamepad::BackButton> back_;
    Hooks hooks_;
    input::MappingScopes scopes_;
    RemovedBindings removed_;
    observe::Observable<input::MappingScopes> saved_;
    /// What the page edits while it is open.
    Target target_;
    ChordCapture capture_;
    /// What the picker up picks for: a button, a stick, a chord, the Guide chords' held button, or
    /// the game's Steam Input.
    std::variant<std::monostate, gamepad::Button, gamepad::Stick, input::PadChord, Held,
                 ChordButtonPick, Speed>
        picking_;
    bool pickingSteam_{false};
    MappingOffer offer_;
    /// The button the Guide chords on the board are held on.
    gamepad::Button held_{gamepad::Button::Guide};
};

} // namespace opensu::app
