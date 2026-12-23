// mapping_choices — what a mapping picker offers, in Steam Input's tabs: Controller buttons,
// Keyboard keys, Frequent shortcuts (key combinations games use), Mouse (the mouse's buttons, and
// the gyro as the mouse while the button is held) and System functions (the shell actions a button
// or chord performs). A button's picker has them all, and Remove override when the level edited
// sets the button; a game chord's has all but Mouse, Off when
// a level under it has the chord (an override that turns it off there) and Remove override when the
// level edited sets it; a Guide chord's (the shell's own) has System functions alone and Remove,
// since a shell chord only performs actions. The gyro mouse's speed has a picker of its own, and a
// stick's offers the stick itself and the mouse at each speed. The tiles carry the choices behind
// them, which the mapping editor applies.
#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "input/button_map.hpp"
#include "ui/mapping_board_layout.hpp"

namespace opensu::app {

/// The picker's tile that takes away what the level edited sets ("Remove override"), or a global
/// chord ("Remove").
struct RemoveChoice {
    bool override{true};

    bool operator==(const RemoveChoice&) const = default;
};

/// A game chord's Off tile: the level edited turns off the chord a level under it has.
struct OffChoice {
    bool operator==(const OffChoice&) const = default;
};

/// The Mouse tab's tile: the gyro as the mouse while the button is held, at the speed the mapping
/// has.
struct GyroChoice {
    bool operator==(const GyroChoice&) const = default;
};

/// A tile of the gyro mouse's speed, in percent.
struct SpeedChoice {
    int speed{100};

    bool operator==(const SpeedChoice&) const = default;
};

/// A tile of a stick's picker: the stick itself, or the mouse at a speed.
struct StickChoice {
    input::StickOutput output;

    bool operator==(const StickChoice&) const = default;
};

/// What a tile picks.
using MappingChoiceValue =
    std::variant<input::PadOutput, input::Action, input::Combo, RemoveChoice, OffChoice, GyroChoice,
                 SpeedChoice, input::MouseButton, StickChoice>;

/// The tile that picks what `output` is.
[[nodiscard]] MappingChoiceValue choiceOf(const input::ButtonOutput& output);

/// The tabs' names, in Steam Input's order.
inline constexpr std::string_view controllerTab = "Controller buttons";
inline constexpr std::string_view keyboardTab = "Keyboard keys";
inline constexpr std::string_view shortcutsTab = "Frequent shortcuts";
inline constexpr std::string_view mouseTab = "Mouse";
inline constexpr std::string_view speedTab = "Gyro mouse speed";
inline constexpr std::string_view stickTab = "What the stick does";
/// The Mouse tab's gyro tile, and the tile that leaves a stick itself.
inline constexpr std::string_view gyroTile = "Gyro as mouse while held";
inline constexpr std::string_view stickTile = "The stick itself";
inline constexpr std::string_view systemTab = "System functions";

/// The key combinations on Frequent shortcuts.
[[nodiscard]] std::vector<input::Combo> frequentShortcuts();
/// The glyph keys of `output`'s buttons, Select and Start first as a chord's modifier would be.
[[nodiscard]] std::vector<std::string> glyphsOf(const input::PadOutput& output,
                                                input::BackNames back = gamepad::namedBackButtons);

class MappingOffer {
  public:
    /// What a pad button can send; Remove override when the level edited sets it.
    [[nodiscard]] static MappingOffer forButton(bool removable);
    /// What a game chord can do; Off when a level under the one edited has it on, Remove override
    /// when the level edited sets it.
    [[nodiscard]] static MappingOffer forChord(bool removable, bool offable);
    /// What a global chord can do, the same as a game's; Remove when it does something.
    [[nodiscard]] static MappingOffer forShellChord(bool removable);
    /// The button a global chord is held on: Guide, the machine's own chord button, the pad
    /// buttons, then the back buttons `back` names.
    [[nodiscard]] static MappingOffer forHeld(input::BackNames back, gamepad::Button machine);
    /// The button the global chords start from: none, then `input::chordButtonChoices` (the back
    /// buttons among them only as `back` names them, quick settings only on a machine whose own
    /// chord button it is).
    [[nodiscard]] static MappingOffer forChordButton(input::BackNames back,
                                                     gamepad::Button machine);
    /// What a pad gesture can do: nothing, or an action.
    [[nodiscard]] static MappingOffer forGesture();
    /// What a stick can do; Remove override when the level edited sets it.
    [[nodiscard]] static MappingOffer forStick(bool removable);
    /// The gyro mouse's speeds (`input::mouseSpeeds`).
    [[nodiscard]] static MappingOffer forGyroSpeed();

    /// The picker for the `source` glyphs (or `label` without any), focused on `current` where it
    /// is offered, else on the first tile of the tab named `opening`, else on the first tile.
    [[nodiscard]] ui::MappingPick pick(std::vector<std::string> source, std::string label,
                                       const std::optional<MappingChoiceValue>& current,
                                       std::string_view opening = {}) const;
    /// The choice behind tile `at`, or nothing past the last.
    [[nodiscard]] std::optional<MappingChoiceValue> at(std::size_t at) const;

  private:
    struct Tile {
        MappingChoiceValue value;
        std::size_t tab{0};
        std::size_t group{0};
    };

    /// What any chord can do.
    [[nodiscard]] static MappingOffer chordTargets();
    std::size_t addTab(std::string_view name);
    void add(MappingChoiceValue value, std::size_t tab, std::size_t group);
    /// The pad buttons, in groups from `group` on: face, shoulders, d-pad, sticks, Select and
    /// Start.
    void addButtons(std::size_t tab, std::size_t group);
    /// Every key a keyboard output can press, in groups.
    void addKeys(std::size_t tab);
    void addShortcuts(std::size_t tab);
    void addClicks(std::size_t tab);
    void addActions(std::size_t tab);

    std::vector<std::string> tabs_;
    std::vector<Tile> tiles_;
    /// The names the back buttons' tiles carry.
    input::BackNames back_{gamepad::namedBackButtons};
};

} // namespace opensu::app
