#include "on_screen_keyboard.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace opensu::ui {
namespace {

/// The dock with its margin is a fifth of iiSU's 480 dp reference height.
constexpr float dockHeightDp = 92.0f;
constexpr float dockMarginDp = 4.0f;
constexpr float dockPaddingDp = 5.0f;
constexpr float dockRadiusDp = 14.0f;
constexpr float dockShare = 0.2f;
/// However large the player makes it, half the frame stays the screen's.
constexpr float largestDockShare = 0.5f;
constexpr float columnGapDp = 14.0f;
constexpr float stripHeightDp = 24.0f;
constexpr float hintHeightDp = 22.0f;
constexpr float previewHeightDp = 16.0f;
constexpr float settingsButtonDp = 78.0f;
constexpr float rowGapDp = 5.0f;
constexpr float petalDistanceDp = 30.0f;
constexpr float petalRadiusDp = 10.5f;
constexpr float faceDistanceDp = 26.0f;
constexpr float faceRadiusDp = 13.5f;
constexpr float wheelColumnDp = 340.0f;
constexpr float keyWidthDp = 40.0f;
constexpr float keyGapDp = 3.0f;
constexpr float keyRowGapDp = 2.5f;
constexpr float gridColumnDp = 220.0f;

constexpr float cardWidthDp = 300.0f;
constexpr float cardPaddingDp = 6.0f;
constexpr float cardTitleDp = 18.0f;
constexpr float cardRowDp = 24.0f;
constexpr float cardGapDp = 3.0f;
/// A row's controls, right-aligned in it.
constexpr float cardControlsDp = 188.0f;
constexpr float cardStepDp = 40.0f;
constexpr float cardBackDp = 56.0f;

// The grid's rows of digits and letters, filled up to its columns with signs.
constexpr std::string_view digits = "1234567890*+";
constexpr std::array<std::string_view, letterRows> fillers{"", "'", "-.&"};
/// Escaped paths and drives make Linux and Windows paths typeable.
constexpr std::array<Letter, 3> pathSigns{{{"/", "/"}, {":", ":"}, {"\\", "\\"}}};

/// Four rows of characters, then the row of seven keys below them.
template <input::KeyboardLanguage language> constexpr auto makeKeys() {
    constexpr int columns = gridKeyColumns(language);
    std::array<GridKey, static_cast<std::size_t>(columns) * (gridKeyRows - 1) + 7> keys{};
    std::size_t count = 0;
    int row = 0;
    int column = 0;
    const auto put = [&](KeyKind kind, Letter character, std::string_view label, int span) {
        keys[count++] = GridKey{kind, character, label, row, column, span};
        column += span;
    };
    const auto sign = [&](std::string_view text) {
        put(KeyKind::Character, {text, text}, {}, 1);
    };
    for (std::size_t digit = 0; digit < static_cast<std::size_t>(columns); ++digit) {
        sign(digits.substr(digit, 1));
    }
    const auto& letters = lettersOf(language);
    for (std::size_t i = 0; i < letters.size(); ++i) {
        ++row;
        column = 0;
        for (const Letter& letter : letters[i]) {
            put(KeyKind::Character, letter, {}, 1);
        }
        const auto left = static_cast<std::size_t>(columns - column);
        for (std::size_t filler = 0; filler < left; ++filler) {
            sign(fillers[i].substr(filler, 1));
        }
    }
    ++row;
    column = 0;
    for (const Letter& path : pathSigns) {
        put(KeyKind::Character, path, {}, 1);
    }
    put(KeyKind::Space, {" ", " "}, "Space", columns - 8);
    put(KeyKind::Paste, {}, "Paste", 2);
    put(KeyKind::Backspace, {}, "Delete", 2);
    put(KeyKind::Done, {}, "Done", 1);
    return keys;
}

// The digits' and signs' petals, clockwise from the top, four characters each: X, Y, B, A.
constexpr std::string_view numberSet = "1234567890.,+-*/=%()<>[]#$&@_:;~";
constexpr std::string_view symbolSet = "!?'\"@#$%^&*~()[]{}<>-_=+\\|/`:;,.";
static_assert(numberSet.size() == wheelLetters && symbolSet.size() == wheelLetters &&
              wheelLetters == daisyPetals * daisyFaces);

float centreOf(const GridKey& key) noexcept {
    return static_cast<float>(key.column) + static_cast<float>(key.span - 1) * 0.5f;
}

float keysWidthDp(input::KeyboardStyle style, input::KeyboardLanguage language) noexcept {
    const auto columns = static_cast<float>(gridKeyColumns(language));
    return style == input::KeyboardStyle::DaisyWheel
               ? 2.0f * (petalDistanceDp + petalRadiusDp)
               : columns * keyWidthDp + (columns - 1.0f) * keyGapDp;
}

float columnWidthDp(input::KeyboardStyle style) noexcept {
    return style == input::KeyboardStyle::DaisyWheel ? wheelColumnDp : gridColumnDp;
}

float dockWidthDp(input::KeyboardStyle style, input::KeyboardLanguage language) noexcept {
    const float diamond = style == input::KeyboardStyle::DaisyWheel
                              ? 2.0f * (faceDistanceDp + faceRadiusDp) + columnGapDp
                              : 0.0f;
    return 2.0f * dockPaddingDp + keysWidthDp(style, language) + columnGapDp +
           columnWidthDp(style) + diamond;
}

/// Pixels per dp inside the dock in `style` at `size` percent, as `frame` has room.
float dockUnit(const Rect& frame, float dp, input::KeyboardStyle style, int size,
               input::KeyboardLanguage language) noexcept {
    const float tall = frame.height / (dockHeightDp + dockMarginDp);
    const float asked = std::min(dp, tall * dockShare) * static_cast<float>(size) / 100.0f;
    return std::min({asked, tall * largestDockShare,
                     frame.width / (dockWidthDp(style, language) + 2.0f * dockMarginDp)});
}

/// `OnScreenKeyboard::stick_`'s slot for `direction`.
std::size_t stickSlot(Direction direction) noexcept {
    switch (direction) {
    case Direction::Up:
        return 0;
    case Direction::Down:
        return 1;
    case Direction::Left:
        return 2;
    case Direction::Right:
        return 3;
    }
    return 0;
}

constexpr auto englishKeys = makeKeys<input::KeyboardLanguage::English>();
constexpr auto turkishKeys = makeKeys<input::KeyboardLanguage::Turkish>();

} // namespace

std::pair<float, float> faceStep(DaisyFace face) noexcept {
    switch (face) {
    case DaisyFace::X:
        return {-1.0f, 0.0f};
    case DaisyFace::Y:
        return {0.0f, -1.0f};
    case DaisyFace::B:
        return {1.0f, 0.0f};
    case DaisyFace::A:
        return {0.0f, 1.0f};
    }
    return {};
}

std::span<const GridKey> gridKeys(input::KeyboardLanguage language) noexcept {
    return language == input::KeyboardLanguage::Turkish ? std::span<const GridKey>{turkishKeys}
                                                        : std::span<const GridKey>{englishKeys};
}

std::string_view daisyCharacter(DaisySet set, std::size_t petal, DaisyFace face,
                                input::KeyboardLanguage language) noexcept {
    const std::size_t at = petal * daisyFaces + static_cast<std::size_t>(face);
    switch (set) {
    case DaisySet::Letters:
        return wheelLettersOf(language)[at].plain;
    case DaisySet::Capitals:
        return wheelLettersOf(language)[at].capital;
    case DaisySet::Numbers:
        return numberSet.substr(at, 1);
    case DaisySet::Symbols:
        return symbolSet.substr(at, 1);
    }
    return {};
}

std::string_view daisySetLabel(DaisySet set) noexcept {
    switch (set) {
    case DaisySet::Letters:
        return "abc";
    case DaisySet::Capitals:
        return "ABC";
    case DaisySet::Numbers:
        return "123";
    case DaisySet::Symbols:
        return "#+=";
    }
    return {};
}

std::optional<std::size_t> petalPointedAt(bool up, bool down, bool left, bool right) noexcept {
    const int x = (right ? 1 : 0) - (left ? 1 : 0);
    const int y = (down ? 1 : 0) - (up ? 1 : 0);
    // Clockwise from the top, by (x, y) with y growing downwards.
    constexpr std::array<std::pair<int, int>, daisyPetals> petals{
        {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}}};
    for (std::size_t petal = 0; petal < petals.size(); ++petal) {
        if (petals[petal] == std::pair{x, y}) {
            return petal;
        }
    }
    return std::nullopt;
}

KeyboardLayout layoutKeyboard(const Rect& frame, float dp, input::KeyboardStyle style, bool preview,
                              int size, input::KeyboardLanguage language) {
    KeyboardLayout layout;
    const bool wheel = style == input::KeyboardStyle::DaisyWheel;
    const float keysDp = keysWidthDp(style, language);
    const float unit = dockUnit(frame, dp, style, size, language);
    layout.unit = unit;
    const float width = dockWidthDp(style, language) * unit;
    const float height = dockHeightDp * unit;
    layout.panel = Rect{frame.x + (frame.width - width) * 0.5f,
                        frame.bottom() - dockMarginDp * unit - height, width, height};
    layout.panelRadius = dockRadiusDp * unit;
    const float pad = dockPaddingDp * unit;
    const float inner = height - 2.0f * pad;
    const float top = layout.panel.y + pad;
    float x = layout.panel.x + pad;
    if (wheel) {
        layout.ring = Rect{x, top + (inner - keysDp * unit) * 0.5f, keysDp * unit, keysDp * unit};
        layout.petalDistance = petalDistanceDp * unit;
        layout.petalRadius = petalRadiusDp * unit;
        const float diamond = 2.0f * (faceDistanceDp + faceRadiusDp) * unit;
        layout.diamond = Rect{layout.panel.right() - pad - diamond, top + (inner - diamond) * 0.5f,
                              diamond, diamond};
        layout.faceDistance = faceDistanceDp * unit;
        layout.faceRadius = faceRadiusDp * unit;
        for (std::size_t petal = 0; petal < daisyPetals; ++petal) {
            layout.keys.push_back(layout.petalBounds(petal));
        }
        for (std::size_t face = 0; face < daisyFaces; ++face) {
            layout.keys.push_back(layout.faceBounds(static_cast<DaisyFace>(face)));
        }
    } else {
        const float keyHeight = (inner - static_cast<float>(gridKeyRows - 1) * keyRowGapDp * unit) /
                                static_cast<float>(gridKeyRows);
        for (const GridKey& key : gridKeys(language)) {
            const auto span = static_cast<float>(key.span);
            layout.keys.push_back(
                Rect{x + static_cast<float>(key.column) * (keyWidthDp + keyGapDp) * unit,
                     top + static_cast<float>(key.row) * (keyHeight + keyRowGapDp * unit),
                     (span * keyWidthDp + (span - 1.0f) * keyGapDp) * unit, keyHeight});
        }
    }
    x += (keysDp + columnGapDp) * unit;
    const float column = columnWidthDp(style) * unit;
    const float gap = rowGapDp * unit;
    const float line = previewHeightDp * unit;
    const float rows = (stripHeightDp + hintHeightDp) * unit + 2.0f * gap + line;
    float y = top + (inner - rows) * 0.5f;
    const float button = settingsButtonDp * unit;
    layout.settings = Rect{x + column - button, y, button, line};
    if (preview) {
        layout.preview = Rect{x, y, column - button - gap, line};
    }
    y += line + gap;
    layout.strip = Rect{x, y, column, stripHeightDp * unit};
    y += stripHeightDp * unit + gap;
    layout.hints = Rect{x, y, column, hintHeightDp * unit};
    return layout;
}

KeyboardSettingsLayout layoutKeyboardSettings(const KeyboardLayout& dock) {
    const float unit = dock.unit;
    const float pad = cardPaddingDp * unit;
    const float gap = cardGapDp * unit;
    const float row = cardRowDp * unit;
    const float width = cardWidthDp * unit;
    const float height =
        2.0f * pad + cardTitleDp * unit + static_cast<float>(keyboardSettingsRows) * (row + gap);
    KeyboardSettingsLayout card;
    card.panel = Rect{dock.panel.centreX() - width * 0.5f,
                      dock.panel.y - dockMarginDp * unit - height, width, height};
    card.panelRadius = dockRadiusDp * unit;
    const float left = card.panel.x + pad;
    const float inner = width - 2.0f * pad;
    card.title = Rect{left, card.panel.y + pad, inner, cardTitleDp * unit};
    for (std::size_t i = 0; i < keyboardSettingsRows; ++i) {
        card.rows[i] =
            Rect{left, card.title.bottom() + gap + static_cast<float>(i) * (row + gap), inner, row};
    }
    const auto place = [&card](KeyboardSettingsPart part, const Rect& at) {
        card.parts[static_cast<std::size_t>(part)] = at;
    };
    const float back = cardBackDp * unit;
    place(KeyboardSettingsPart::Toggle,
          Rect{card.title.right() - back, card.title.y, back, card.title.height});
    // The controls stand a gap inside their row, which shows the focus around them.
    const float controls = cardControlsDp * unit;
    const float x = left + inner - gap - controls;
    const float tall = row - 2.0f * gap;
    const Rect& size = card.rows[static_cast<std::size_t>(KeyboardSettingsRow::Size)];
    const float step = cardStepDp * unit;
    place(KeyboardSettingsPart::Smaller, Rect{x, size.y + gap, step, tall});
    place(KeyboardSettingsPart::Larger, Rect{x + controls - step, size.y + gap, step, tall});
    card.value = Rect{x + step, size.y + gap, controls - 2.0f * step, tall};
    const Rect& style = card.rows[static_cast<std::size_t>(KeyboardSettingsRow::Style)];
    const float half = (controls - gap) * 0.5f;
    place(KeyboardSettingsPart::DaisyWheel, Rect{x, style.y + gap, half, tall});
    place(KeyboardSettingsPart::Regular, Rect{x + half + gap, style.y + gap, half, tall});
    const Rect& language = card.rows[static_cast<std::size_t>(KeyboardSettingsRow::Language)];
    place(KeyboardSettingsPart::English, Rect{x, language.y + gap, half, tall});
    place(KeyboardSettingsPart::Turkish, Rect{x + half + gap, language.y + gap, half, tall});
    return card;
}

Rect KeyboardLayout::petalBounds(std::size_t petal) const noexcept {
    const double angle =
        static_cast<double>(petal) * 2.0 * std::numbers::pi / static_cast<double>(daisyPetals);
    const float x = ring.centreX() + petalDistance * static_cast<float>(std::sin(angle));
    const float y = ring.centreY() - petalDistance * static_cast<float>(std::cos(angle));
    return Rect{x - petalRadius, y - petalRadius, 2.0f * petalRadius, 2.0f * petalRadius};
}

Rect KeyboardLayout::faceBounds(DaisyFace face) const noexcept {
    const auto [stepX, stepY] = faceStep(face);
    const float x = diamond.centreX() + stepX * faceDistance;
    const float y = diamond.centreY() + stepY * faceDistance;
    return Rect{x - faceRadius, y - faceRadius, 2.0f * faceRadius, 2.0f * faceRadius};
}

void OnScreenKeyboard::open(bool grid) {
    style_ = grid ? input::KeyboardStyle::Regular : chosen_.style;
    restart();
    settings_ = false;
    open_ = true;
}

void OnScreenKeyboard::restart() noexcept {
    shifted_ = false;
    key_ = 0;
    anchor_ = centreOf(gridKeys(language())[0]);
    set_ = DaisySet::Letters;
    stick_ = {};
    pointed_ = false;
    pointerPetal_.reset();
}

int OnScreenKeyboard::size() const noexcept {
    int size = chosen_.size;
    if (room_.width <= 0.0f) {
        return size;
    }
    while (size - input::keyboardSizeStep >= input::minKeyboardSize &&
           dockUnit(room_, dp_, style_, size - input::keyboardSizeStep, language()) >=
               dockUnit(room_, dp_, style_, size, language())) {
        size -= input::keyboardSizeStep;
    }
    return size;
}

void OnScreenKeyboard::openSettings() noexcept {
    settings_ = true;
    settingsRow_ = KeyboardSettingsRow::Size;
    // The stick walks the settings now, so its petal is let go.
    stick_ = {};
    pointed_ = false;
    pointerPetal_.reset();
}

bool OnScreenKeyboard::focusSettingsRow(KeyboardSettingsRow row) noexcept {
    const bool changed = row != settingsRow_;
    settingsRow_ = row;
    return changed;
}

bool OnScreenKeyboard::resizes(int step) const noexcept {
    const int from = size();
    const int to = std::clamp(from + step * input::keyboardSizeStep, input::minKeyboardSize,
                              input::maxKeyboardSize);
    if (to == from) {
        return false;
    }
    return to < from || room_.width <= 0.0f ||
           dockUnit(room_, dp_, style_, to, language()) >
               dockUnit(room_, dp_, style_, from, language());
}

bool OnScreenKeyboard::resize(int step) noexcept {
    if (!resizes(step)) {
        return false;
    }
    chosen_.size = std::clamp(size() + step * input::keyboardSizeStep, input::minKeyboardSize,
                              input::maxKeyboardSize);
    return true;
}

bool OnScreenKeyboard::restyle(input::KeyboardStyle style) noexcept {
    if (style == style_ && style == chosen_.style) {
        return false;
    }
    chosen_.style = style;
    if (style != style_) {
        style_ = style;
        restart();
    }
    return true;
}

bool OnScreenKeyboard::speak(input::KeyboardLanguage language) noexcept {
    if (language == this->language()) {
        return false;
    }
    chosen_.language = language;
    restart();
    return true;
}

void OnScreenKeyboard::close() noexcept {
    open_ = false;
    settings_ = false;
    lent_ = false;
    preview_.reset();
    stick_ = {};
    pointed_ = false;
    pointerPetal_.reset();
}

void OnScreenKeyboard::openOverGame(bool grid) {
    open(grid);
    preview_.emplace();
}

void OnScreenKeyboard::echo(std::string_view typed) {
    if (preview_) {
        preview_->append(typed);
    }
}

void OnScreenKeyboard::echoErase() noexcept {
    if (preview_) {
        eraseLast(*preview_);
    }
}

bool OnScreenKeyboard::focusKey(std::size_t index) {
    if (style_ == input::KeyboardStyle::DaisyWheel) {
        if (index >= daisyKeys) {
            return false;
        }
        const bool changed = index != key_ || !pointed_;
        key_ = index;
        pointed_ = true;
        if (index < daisyPetals) {
            pointerPetal_ = index;
        }
        return changed;
    }
    if (index >= gridKeys(language()).size()) {
        return false;
    }
    const bool changed = index != key_;
    key_ = index;
    anchor_ = centreOf(gridKeys(language())[key_]);
    return changed;
}

bool OnScreenKeyboard::move(Direction direction) {
    if (style_ != input::KeyboardStyle::Regular) {
        return false;
    }
    const std::span<const GridKey> keys = gridKeys(language());
    const GridKey& here = keys[key_];
    if (direction == Direction::Left || direction == Direction::Right) {
        const int step = direction == Direction::Left ? -1 : 1;
        const auto next = static_cast<long>(key_) + step;
        if (next < 0 || next >= static_cast<long>(keys.size()) ||
            keys[static_cast<std::size_t>(next)].row != here.row) {
            return false;
        }
        return focusKey(static_cast<std::size_t>(next));
    }
    const int row = here.row + (direction == Direction::Up ? -1 : 1);
    if (row < 0 || row >= gridKeyRows) {
        return false;
    }
    std::size_t best = key_;
    float nearest = 1e9f;
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const float distance = std::abs(centreOf(keys[i]) - anchor_);
        if (keys[i].row == row && distance < nearest) {
            nearest = distance;
            best = i;
        }
    }
    const float keep = anchor_;
    const bool moved = focusKey(best);
    anchor_ = keep;
    return moved;
}

KeyPress OnScreenKeyboard::press() {
    if (style_ == input::KeyboardStyle::DaisyWheel) {
        if (!pointed_) {
            return {};
        }
        pointed_ = false;
        if (key_ < daisyPetals) {
            return {};
        }
        return KeyPress{.typed = typeFace(static_cast<DaisyFace>(key_ - daisyPetals))};
    }
    const GridKey& key = gridKeys(language())[key_];
    switch (key.kind) {
    case KeyKind::Character:
        return KeyPress{.typed =
                            std::string{shifted_ ? key.character.capital : key.character.plain}};
    case KeyKind::Space:
        return KeyPress{.typed = " "};
    case KeyKind::Backspace:
        return KeyPress{.typed = {}, .erase = true};
    case KeyKind::Paste:
        return KeyPress{.typed = {}, .erase = false, .done = false, .paste = true};
    case KeyKind::Done:
        return KeyPress{.typed = {}, .erase = false, .done = true};
    }
    return {};
}

void OnScreenKeyboard::cycleSet(int step) noexcept {
    const auto count = static_cast<int>(daisySets);
    set_ = static_cast<DaisySet>((static_cast<int>(set_) + step % count + count) % count);
}

bool OnScreenKeyboard::stick(Direction direction, bool held) noexcept {
    const std::optional<std::size_t> before = petal();
    stick_[stickSlot(direction)] = held;
    if (petalPointedAt(stick_[0], stick_[1], stick_[2], stick_[3])) {
        // The stick takes the petal from the pointer.
        pointed_ = false;
        pointerPetal_.reset();
    }
    return petal() != before;
}

std::optional<std::size_t> OnScreenKeyboard::petal() const noexcept {
    if (const std::optional<std::size_t> held =
            petalPointedAt(stick_[0], stick_[1], stick_[2], stick_[3])) {
        return held;
    }
    return pointerPetal_;
}

std::string OnScreenKeyboard::typeFace(DaisyFace face) {
    const std::optional<std::size_t> picked = petal();
    if (!picked) {
        return {};
    }
    pointed_ = false;
    return std::string{daisyCharacter(set_, *picked, face, language())};
}

} // namespace opensu::ui
