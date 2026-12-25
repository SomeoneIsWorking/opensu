// on_screen_keyboard — the one on-screen keyboard a pad types with, an input method docked along
// the bottom edge: it types into the focused text field (a search, a folder path, a password)
// through the interface toolkit's typed text, Erase and Submit, and holds no line of its own; over
// a game it types into the game's window and echoes what it typed on a preview line. The
// daisy wheel has eight petals of four characters in four sets; the left stick picks a petal and A,
// B, X and Y type its characters. The regular grid is walked with the D-pad. Both have the letters
// of the player's language (`keyboard_letters`). Its settings, its size, which of the two it is and
// the language, open on a card above it. Pure state, tested without a window;
// `keyboard_buttons` is its pad buttons and `on_screen_keyboard_painter` draws it.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "grid_focus.hpp"
#include "home_layout.hpp"
#include "input/keyboard_style.hpp"
#include "keyboard_letters.hpp"

namespace opensu::ui {

/// What a key of the regular grid does.
enum class KeyKind : std::uint8_t { Character, Space, Backspace, Paste, Done };

/// One key of the regular grid: its place in the grid and what it types or does.
struct GridKey {
    KeyKind kind;
    /// The character typed, for `Character`.
    Letter character;
    /// Its name; empty for `Character`, which shows its capital.
    std::string_view label;
    int row;
    int column;
    int span;
};

inline constexpr int gridKeyRows = 5;

/// How many columns the grid of `language` has.
[[nodiscard]] constexpr int gridKeyColumns(input::KeyboardLanguage language) noexcept {
    return static_cast<int>(lettersOf(language)[0].size());
}

/// The regular grid's keys, row by row, left to right.
[[nodiscard]] std::span<const GridKey> gridKeys(input::KeyboardLanguage language) noexcept;

/// The daisy wheel's petals, clockwise from the top, and the four characters on each.
inline constexpr std::size_t daisyPetals = 8;
inline constexpr std::size_t daisyFaces = 4;

/// A face button on a petal, in the order a petal shows them: left, top, right, bottom.
enum class DaisyFace : std::uint8_t { X, Y, B, A };

/// The wheel's character sets, which LT and RT cycle.
enum class DaisySet : std::uint8_t { Letters, Capitals, Numbers, Symbols };
inline constexpr std::size_t daisySets = 4;

/// The character on `face` of `petal` in `set`.
[[nodiscard]] std::string_view daisyCharacter(DaisySet set, std::size_t petal, DaisyFace face,
                                              input::KeyboardLanguage language) noexcept;
/// What the set is called on the wheel: "abc", "ABC", "123", "#+=".
[[nodiscard]] std::string_view daisySetLabel(DaisySet set) noexcept;
/// The petal the left stick's held directions point at (0 is up, then clockwise), or nothing when
/// it is centred.
[[nodiscard]] std::optional<std::size_t> petalPointedAt(bool up, bool down, bool left,
                                                        bool right) noexcept;

/// The wheel's keys a pointer can press: the eight petals, then the four faces of the picked one
/// in `DaisyFace` order.
inline constexpr std::size_t daisyKeys = daisyPetals + daisyFaces;

/// Where the keyboard's parts stand in a frame, in pixels. It docks along the bottom edge, centred,
/// at its default size no taller than a fifth of the frame.
struct KeyboardLayout {
    Rect panel;
    float panelRadius{};
    /// Pixels per dp inside the dock: the frame's, shrunk when the dock would not fit.
    float unit{};
    /// The keys a pointer can press: one per `gridKeys` entry, or the wheel's `daisyKeys`.
    std::vector<Rect> keys;
    /// The square the wheel's ring of petals fills, the distance from its centre to each petal and
    /// a petal's radius.
    Rect ring;
    float petalDistance{};
    float petalRadius{};
    /// The square the picked petal's characters fill in the A/B/X/Y diamond, the distance from its
    /// centre to each face and a face's radius.
    Rect diamond;
    float faceDistance{};
    float faceRadius{};
    /// The wheel's sets and shoulder buttons, or the grid's first line of hints.
    Rect strip;
    /// The line the button hints stand on.
    Rect hints;
    /// The button that opens and closes the keyboard's settings, on the line above the strip.
    Rect settings;
    /// Over a game, the rest of that line, which echoes what was typed into it; empty otherwise.
    Rect preview;

    /// The circle `petal` fills.
    [[nodiscard]] Rect petalBounds(std::size_t petal) const noexcept;
    /// The circle `face` fills in the diamond.
    [[nodiscard]] Rect faceBounds(DaisyFace face) const noexcept;
};

/// Where `face` sits on a petal or in the diamond, as a unit step from its centre (y down).
[[nodiscard]] std::pair<float, float> faceStep(DaisyFace face) noexcept;

/// The keyboard in `style` docked in `frame`, with the preview line over a game when `preview`,
/// `size` percent of its default size as far as the frame has room, with the letters of `language`.
[[nodiscard]] KeyboardLayout
layoutKeyboard(const Rect& frame, float dp, input::KeyboardStyle style, bool preview = false,
               int size = input::defaultKeyboardSize,
               input::KeyboardLanguage language = input::KeyboardLanguage::English);

/// The rows of the keyboard's settings, top to bottom.
enum class KeyboardSettingsRow : std::uint8_t { Size, Style, Language };
inline constexpr std::size_t keyboardSettingsRows = 3;

/// What a pointer can press on the keyboard's settings; `Toggle` opens and closes them.
enum class KeyboardSettingsPart : std::uint8_t {
    Toggle,
    Smaller,
    Larger,
    DaisyWheel,
    Regular,
    English,
    Turkish,
};
inline constexpr std::size_t keyboardSettingsParts = 7;

/// Where the keyboard's settings stand, in pixels: a card centred on top of the dock.
struct KeyboardSettingsLayout {
    Rect panel;
    float panelRadius{};
    Rect title;
    /// By `KeyboardSettingsRow`.
    std::array<Rect, keyboardSettingsRows> rows{};
    /// Between Smaller and Larger, where the size reads.
    Rect value;
    /// By `KeyboardSettingsPart`; `Toggle` is the card's Back.
    std::array<Rect, keyboardSettingsParts> parts{};

    [[nodiscard]] const Rect& part(KeyboardSettingsPart part) const noexcept {
        return parts[static_cast<std::size_t>(part)];
    }
};

/// The settings' card over the keyboard docked as `dock`.
[[nodiscard]] KeyboardSettingsLayout layoutKeyboardSettings(const KeyboardLayout& dock);

/// What pressing the focused key asked for.
struct KeyPress {
    /// The characters typed; empty for none.
    std::string typed;
    /// The character before the caret goes (Delete).
    bool erase{false};
    /// The player is done (Done).
    bool done{false};
    /// The clipboard goes into the field (Paste).
    bool paste{false};
};

class OnScreenKeyboard {
  public:
    /// The style the next `open` uses; an open keyboard keeps its own.
    void setStyle(input::KeyboardStyle style) noexcept {
        chosen_.style = style;
    }
    /// The size it is drawn at from now on, in percent of the default.
    void setSize(int percent) noexcept {
        chosen_.size = percent;
    }
    /// The language of its letters from now on: `chosen`, or `system`'s where there is none.
    void setLanguage(std::optional<input::KeyboardLanguage> chosen,
                     input::KeyboardLanguage system) noexcept {
        chosen_.language = chosen;
        systemLanguage_ = system;
    }
    [[nodiscard]] input::KeyboardLanguage language() const noexcept {
        return chosen_.language.value_or(systemLanguage_);
    }
    /// How see-through its touch form is, which it only keeps.
    void setSeeThrough(int percent) noexcept {
        chosen_.seeThrough = percent;
    }
    /// What the player chose, here or before.
    [[nodiscard]] const input::KeyboardChoice& choice() const noexcept {
        return chosen_;
    }
    /// The frame it docks in and its pixels per dp, which bound how large it grows.
    void setRoom(const Rect& frame, float dp) noexcept {
        room_ = frame;
        dp_ = dp;
    }
    /// The size it shows at: the chosen one, or the smallest that already fills the room.
    [[nodiscard]] int size() const noexcept;
    /// The style the keyboard shows.
    [[nodiscard]] input::KeyboardStyle style() const noexcept {
        return style_;
    }

    /// Whether the grid's letter keys type capitals; X toggles it.
    [[nodiscard]] bool shifted() const noexcept {
        return shifted_;
    }
    void toggleShift() noexcept {
        shifted_ = !shifted_;
    }

    /// Opens on the first key, without capitals, the wheel on letters with no petal picked; in
    /// the chosen style, or with `grid` the regular grid.
    void open(bool grid);
    /// Opened over a game, where it echoes what it types into it on a preview line; the game keeps
    /// the text.
    void openOverGame(bool grid);
    /// What was typed into the game since the keyboard opened over it; nothing over a field.
    [[nodiscard]] const std::optional<std::string>& preview() const noexcept {
        return preview_;
    }
    /// The preview line takes what was typed, or loses its last character (Delete).
    void echo(std::string_view typed);
    void echoErase() noexcept;
    void close() noexcept;
    [[nodiscard]] bool isOpen() const noexcept {
        return open_;
    }

    /// Its settings, open over what it types into until closed or the keyboard closes.
    void openSettings() noexcept;
    void closeSettings() noexcept {
        settings_ = false;
    }
    [[nodiscard]] bool settingsOpen() const noexcept {
        return settings_;
    }
    [[nodiscard]] KeyboardSettingsRow settingsRow() const noexcept {
        return settingsRow_;
    }
    /// Focuses `row`; reports whether focus changed.
    bool focusSettingsRow(KeyboardSettingsRow row) noexcept;
    /// Whether a step smaller (-1) or larger (1) would show.
    [[nodiscard]] bool resizes(int step) const noexcept;
    /// Takes that step; reports whether it did.
    bool resize(int step) noexcept;
    /// Becomes `style` at once, on its first key; reports whether that changed anything.
    bool restyle(input::KeyboardStyle style) noexcept;
    /// Has the letters of `language` at once; reports whether that changed anything.
    bool speak(input::KeyboardLanguage language) noexcept;

    /// The focused key: a `gridKeys` index, or the wheel key the pointer is on (a petal, or
    /// `daisyPetals + face`).
    [[nodiscard]] std::size_t keyFocus() const noexcept {
        return key_;
    }
    /// Focuses key `index` (a `KeyboardLayout::keys` index); reports whether focus changed.
    bool focusKey(std::size_t index);
    /// Walks the grid with the D-pad; reports whether the focus moved.
    bool move(Direction direction);
    /// Presses the focused key: the grid's, or the wheel face the pointer is on (a petal under the
    /// pointer is already picked, so pressing it types nothing).
    KeyPress press();

    /// The wheel's set, and LT or RT stepping it (`step` -1 or 1), wrapping.
    [[nodiscard]] DaisySet set() const noexcept {
        return set_;
    }
    void cycleSet(int step) noexcept;
    /// A left stick direction held or let go; reports whether the picked petal changed.
    bool stick(Direction direction, bool held) noexcept;
    /// The petal picked: the stick's, else the last one the pointer rested on.
    [[nodiscard]] std::optional<std::size_t> petal() const noexcept;
    /// Whether the pointer is on a wheel key, which A then presses.
    [[nodiscard]] bool pointed() const noexcept {
        return pointed_;
    }
    /// Whether the screen has the buttons while no petal is picked: the wheel is up and the focus
    /// is on the screen, off the field it types into.
    [[nodiscard]] bool lent() const noexcept {
        return lent_;
    }
    void lend(bool lent) noexcept {
        lent_ = lent;
    }
    /// `face`'s character on the picked petal; empty with no petal picked.
    [[nodiscard]] std::string typeFace(DaisyFace face);

  private:
    /// Onto the first key, without capitals, the wheel on letters with no petal picked.
    void restart() noexcept;

    input::KeyboardChoice chosen_;
    input::KeyboardLanguage systemLanguage_{input::KeyboardLanguage::English};
    input::KeyboardStyle style_{input::KeyboardStyle::DaisyWheel};
    bool shifted_{false};
    std::size_t key_{0};
    /// The column the grid focus returns to when it moves between rows, in key-grid columns.
    float anchor_{0.0f};
    DaisySet set_{DaisySet::Letters};
    /// The stick directions held: up, down, left, right.
    std::array<bool, 4> stick_{};
    bool pointed_{false};
    /// The petal the pointer last rested on, kept until the stick picks one.
    std::optional<std::size_t> pointerPetal_;
    bool open_{false};
    bool lent_{false};
    std::optional<std::string> preview_;
    bool settings_{false};
    KeyboardSettingsRow settingsRow_{KeyboardSettingsRow::Size};
    /// Empty until known, when any size shows.
    Rect room_;
    float dp_{};
};

} // namespace opensu::ui
