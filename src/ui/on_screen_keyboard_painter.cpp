#include "on_screen_keyboard_painter.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "interface_theme.hpp"
#include "paint.hpp"
#include "round_shape.hpp"

namespace opensu::ui {
namespace {

/// The dock's card lets a little of what is under it through.
constexpr std::uint8_t dockOpacity = 244;
constexpr float keySp = 10.0f;
constexpr float miniSp = 7.5f;
constexpr float faceSp = 17.0f;
constexpr float stripSp = 11.0f;
constexpr float previewSp = 10.0f;
constexpr std::string_view previewPlaceholder = "Typing into the game";
constexpr float keyCornerDp = 4.0f;
constexpr float keyOutlineDp = 1.5f;
constexpr float stickGlyphDp = 14.0f;
constexpr float stripGlyphDp = 17.0f;
constexpr float pillPaddingDp = 6.0f;
constexpr float pillGapDp = 3.0f;
constexpr float stripGapDp = 6.0f;
constexpr float groupGapDp = 14.0f;
/// A button's glyph and label, and its padding, as shares of its height.
constexpr float buttonGlyphShare = 0.9f;
constexpr float buttonLabelShare = 0.62f;
constexpr float buttonPaddingShare = 0.35f;
constexpr float settingSp = 11.0f;
constexpr float settingStepSp = 15.0f;
/// How far a petal's miniature characters sit from its centre, as a share of its radius.
constexpr float miniOffsetShare = 0.5f;
/// How large a face button glyph is drawn in an empty diamond face, as a share of its radius.
constexpr float emptyGlyphShare = 1.2f;
/// The face buttons' glyphs in `DaisyFace` order.
constexpr std::array<std::string_view, daisyFaces> faceGlyphs{"X", "Y", "B", "A"};

Point centreOf(const Rect& rect) noexcept {
    return Point{rect.centreX(), rect.centreY()};
}

/// The first character `face` types on `petal`, as text.
std::string characterOn(const OnScreenKeyboard& keyboard, std::size_t petal, DaisyFace face) {
    return std::string{daisyCharacter(keyboard.set(), petal, face, keyboard.language())};
}

} // namespace

OnScreenKeyboardPainter::Inks
OnScreenKeyboardPainter::inksOf(const theme::Palette& palette) noexcept {
    Colour dock = colourOf(palette.surface);
    dock.a = dockOpacity;
    return Inks{.dock = dock,
                .card = colourOf(palette.control),
                .wheel = colourOf(palette.selected),
                .accent = colourOf(palette.focusFill),
                .onAccent = colourOf(palette.onFocus),
                .ink = colourOf(palette.ink),
                .inkSoft = colourOf(palette.inkMuted)};
}

void OnScreenKeyboardPainter::setPalette(const theme::Palette& palette) noexcept {
    inks_ = inksOf(palette);
}

std::vector<HintPrompt> OnScreenKeyboardPainter::hints(const OnScreenKeyboard& keyboard) const {
    // A physical keyboard types straight into the field, so it needs no key prompts.
    if (prompts_->device.current() == input::Device::KeyboardMouse) {
        return {{"A", "Done"}, {"B", "Close"}};
    }
    // A game keeps its own text, so there is nothing to paste into or clear, and Start is Return.
    const bool game = keyboard.preview().has_value();
    if (keyboard.settingsOpen()) {
        return {{"LEFT", "Change"}, {"B", "Back"}};
    }
    if (keyboard.style() == input::KeyboardStyle::DaisyWheel) {
        if (keyboard.lent() && !keyboard.petal()) {
            return {{"A", "Select"}, {"B", "Back"}, {"-", "Clear"}, {"+", "Done"}};
        }
        std::vector<HintPrompt> wheel{{"LEFT", "Cursor"}};
        if (!keyboard.petal()) {
            if (!game) {
                wheel.emplace_back("A", "Paste");
            }
            wheel.emplace_back("B", "Close");
        }
        if (!game) {
            wheel.emplace_back("-", "Clear");
        }
        wheel.emplace_back("+", game ? "Enter" : "Done");
        return wheel;
    }
    if (prompts_->device.current() == input::Device::Remote) {
        // Space and Done are keys of the grid.
        return {{"A", "Type"},
                {"A", keyboard.shifted() ? "Hold for small letters" : "Hold for capitals"},
                {"B", "Delete"}};
    }
    std::vector<HintPrompt> grid{{"A", "Type"},
                                 {"B", game && keyboard.preview()->empty() ? "Close" : "Delete"},
                                 {"X", keyboard.shifted() ? "Caps on" : "Caps"},
                                 {"Y", "Space"}};
    if (!game) {
        grid.emplace_back("-", "Clear");
    }
    grid.emplace_back("+", game ? "Enter" : "Done");
    return grid;
}

void OnScreenKeyboardPainter::paint(Canvas& canvas, const OnScreenKeyboard& keyboard, Point size,
                                    float dp, const PanelLook& look) const {
    if (look.alpha <= 0.0f) {
        return;
    }
    const KeyboardLayout layout =
        layoutKeyboard(Rect{0.0f, 0.0f, size.x, size.y}, dp, keyboard.style(),
                       keyboard.preview().has_value(), keyboard.size(), keyboard.language());
    const float alpha = look.alpha;
    const PanelScope scope{canvas, centreOf(layout.panel), look.scale};
    canvas.fillRoundRect(onCanvas(layout.panel), layout.panelRadius, withAlpha(inks_.dock, alpha));
    if (const std::optional<std::string>& typed = keyboard.preview()) {
        paintPreview(canvas, *typed, layout.preview, layout.unit, alpha);
    }
    // A remote has no stick to press; Settings › Devices › Buttons and shortcuts has the same choices.
    if (prompts_->device.current() != input::Device::Remote) {
        paintButton(canvas, "R3", "Settings", layout.settings, keyboard.settingsOpen(), alpha);
    }
    if (keyboard.settingsOpen()) {
        paintSettings(canvas, keyboard, layout, alpha);
    }
    const std::vector<HintPrompt> own = hints(keyboard);
    if (keyboard.style() == input::KeyboardStyle::DaisyWheel) {
        paintWheel(canvas, keyboard, layout, alpha);
        const float width = paintStrip(canvas, keyboard, {}, layout.unit, alpha, false);
        const float unit = layout.unit * std::min(1.0f, layout.strip.width / width);
        paintStrip(canvas, keyboard, centreOf(layout.strip), unit, alpha, true);
        paintHints(canvas, own, layout.hints, layout.unit, alpha);
        return;
    }
    paintGrid(canvas, keyboard, layout, alpha);
    // The grid's hints take two lines, the longer half first.
    const std::size_t half = (own.size() + 1) / 2;
    paintHints(canvas, std::span{own}.first(half), layout.strip, layout.unit, alpha);
    paintHints(canvas, std::span{own}.subspan(half), layout.hints, layout.unit, alpha);
}

void OnScreenKeyboardPainter::paintGrid(Canvas& canvas, const OnScreenKeyboard& keyboard,
                                        const KeyboardLayout& layout, float alpha) const {
    const float unit = layout.unit;
    const float cap = keySp * unit;
    const std::span<const GridKey> keys = gridKeys(keyboard.language());
    for (std::size_t i = 0; i < keys.size() && i < layout.keys.size(); ++i) {
        const Rect& box = layout.keys[i];
        const bool focused = i == keyboard.keyFocus();
        const bool done = keys[i].kind == KeyKind::Done;
        const float radius = keyCornerDp * unit;
        canvas.fillRoundRect(onCanvas(box), radius,
                             withAlpha(done ? inks_.accent : inks_.card, alpha));
        if (focused) {
            canvas.strokeRoundRect(onCanvas(box), radius, keyOutlineDp * unit,
                                   withAlpha(done ? inks_.ink : inks_.accent, alpha));
        }
        const Colour ink = withAlpha(done ? inks_.onAccent : inks_.ink, alpha);
        if (keys[i].kind == KeyKind::Character) {
            text_.drawInkCentred(canvas, keys[i].character.capital, centreOf(box), cap, ink);
        } else {
            text_.drawCentred(
                canvas, keys[i].label,
                Point{box.centreX() - text_.measure(keys[i].label, cap) * 0.5f, box.centreY()}, cap,
                ink);
        }
    }
}

void OnScreenKeyboardPainter::paintWheel(Canvas& canvas, const OnScreenKeyboard& keyboard,
                                         const KeyboardLayout& layout, float alpha) const {
    const float unit = layout.unit;
    const std::optional<std::size_t> picked = keyboard.petal();
    const bool pointed = keyboard.pointed();
    canvas.fillCircle(centreOf(layout.ring), layout.ring.width * 0.5f,
                      withAlpha(inks_.wheel, alpha));
    glyphs_.paint(canvas, "L3", centreOf(layout.ring), stickGlyphDp * unit,
                  withAlpha(inks_.inkSoft, alpha));

    const float mini = miniSp * unit;
    for (std::size_t petal = 0; petal < daisyPetals; ++petal) {
        const Rect bounds = layout.petalBounds(petal);
        const bool chosen = picked == petal;
        canvas.fillCircle(centreOf(bounds), layout.petalRadius,
                          withAlpha(chosen ? inks_.accent : inks_.card, alpha));
        if (pointed && keyboard.keyFocus() == petal && !chosen) {
            canvas.ring(gpu2d::Ring{.centre = centreOf(bounds),
                                    .inner = layout.petalRadius - keyOutlineDp * unit,
                                    .outer = layout.petalRadius,
                                    .startDegrees = 0.0f,
                                    .endDegrees = 360.0f},
                        withAlpha(inks_.accent, alpha));
        }
        for (std::size_t face = 0; face < daisyFaces; ++face) {
            const auto shown = static_cast<DaisyFace>(face);
            const auto [stepX, stepY] = faceStep(shown);
            const float offset = layout.petalRadius * miniOffsetShare;
            text_.drawInkCentred(
                canvas, characterOn(keyboard, petal, shown),
                Point{bounds.centreX() + stepX * offset, bounds.centreY() + stepY * offset}, mini,
                withAlpha(chosen ? inks_.onAccent : inks_.ink, alpha));
        }
    }

    // The picked petal's characters where the face buttons that type them sit.
    const float large = faceSp * unit;
    for (std::size_t face = 0; face < daisyFaces; ++face) {
        const auto shown = static_cast<DaisyFace>(face);
        const Rect bounds = layout.faceBounds(shown);
        if (!picked) {
            canvas.fillCircle(centreOf(bounds), layout.faceRadius, withAlpha(inks_.wheel, alpha));
            glyphs_.paint(canvas, faceGlyphs[face], centreOf(bounds),
                          layout.faceRadius * emptyGlyphShare, withAlpha(inks_.inkSoft, alpha));
            continue;
        }
        const bool focused = pointed && keyboard.keyFocus() == daisyPetals + face;
        canvas.fillCircle(centreOf(bounds), layout.faceRadius,
                          withAlpha(focused ? inks_.accent : inks_.card, alpha));
        text_.drawInkCentred(canvas, characterOn(keyboard, *picked, shown), centreOf(bounds), large,
                             withAlpha(focused ? inks_.onAccent : inks_.ink, alpha));
    }
}

float OnScreenKeyboardPainter::paintStrip(Canvas& canvas, const OnScreenKeyboard& keyboard,
                                          Point centre, float unit, float alpha, bool draw) const {
    const float label = stripSp * unit;
    const float glyph = stripGlyphDp * unit;
    const float pillHeight = glyph;
    const Colour ink = withAlpha(inks_.accent, alpha);
    std::array<float, daisySets> pills{};
    float width = glyphs_.advance("LT", glyph) + glyphs_.advance("RT", glyph);
    for (std::size_t set = 0; set < daisySets; ++set) {
        pills[set] = text_.measure(daisySetLabel(static_cast<DaisySet>(set)), label) +
                     2.0f * pillPaddingDp * unit;
        width += pills[set] + pillGapDp * unit;
    }
    width += 2.0f * stripGapDp * unit - pillGapDp * unit;
    const std::array<HintPrompt, 2> shoulders{{{"LB", "Delete"}, {"RB", "Space"}}};
    for (const auto& [key, action] : shoulders) {
        width += groupGapDp * unit + glyphs_.advance(key, glyph) + stripGapDp * unit +
                 text_.measure(action, label);
    }
    if (!draw) {
        return width;
    }
    float x = centre.x - width * 0.5f;
    const auto glyphAt = [&](std::string_view key) {
        const float advance = glyphs_.advance(key, glyph);
        glyphs_.paint(canvas, key, Point{x + advance * 0.5f, centre.y}, glyph, ink);
        x += advance;
    };
    glyphAt("LT");
    x += stripGapDp * unit;
    for (std::size_t set = 0; set < daisySets; ++set) {
        const auto shown = static_cast<DaisySet>(set);
        const bool current = shown == keyboard.set();
        const Rect pill{x, centre.y - pillHeight * 0.5f, pills[set], pillHeight};
        canvas.fillRoundRect(onCanvas(pill), pillHeight * 0.5f,
                             withAlpha(current ? inks_.accent : inks_.card, alpha));
        const std::string_view text = daisySetLabel(shown);
        text_.drawCentred(canvas, text,
                          Point{pill.centreX() - text_.measure(text, label) * 0.5f, centre.y},
                          label, withAlpha(current ? inks_.onAccent : inks_.ink, alpha));
        x += pills[set] + pillGapDp * unit;
    }
    x += stripGapDp * unit - pillGapDp * unit;
    glyphAt("RT");
    for (const auto& [key, action] : shoulders) {
        x += groupGapDp * unit;
        glyphAt(key);
        x += stripGapDp * unit;
        text_.drawCentred(canvas, action, Point{x, centre.y}, label, ink);
        x += text_.measure(action, label);
    }
    return width;
}

void OnScreenKeyboardPainter::paintPreview(Canvas& canvas, std::string_view typed, const Rect& line,
                                           float unit, float alpha) const {
    const float size = previewSp * unit;
    const float pad = pillPaddingDp * unit;
    canvas.fillRoundRect(onCanvas(line), line.height * 0.5f, withAlpha(inks_.card, alpha));
    if (typed.empty()) {
        text_.drawCentred(canvas, previewPlaceholder, Point{line.x + pad, line.centreY()}, size,
                          withAlpha(inks_.inkSoft, alpha));
        return;
    }
    // The end of the line, where the game's caret is, is what stays in view.
    const float room = line.width - 2.0f * pad;
    while (typed.size() > 1 && text_.measure(typed, size) > room) {
        typed = withoutFirst(typed);
    }
    text_.drawCentred(canvas, typed, Point{line.x + pad, line.centreY()}, size,
                      withAlpha(inks_.ink, alpha));
}

void OnScreenKeyboardPainter::paintButton(Canvas& canvas, std::string_view key,
                                          std::string_view label, const Rect& pill, bool chosen,
                                          float alpha) const {
    canvas.fillRoundRect(onCanvas(pill), pill.height * 0.5f,
                         withAlpha(chosen ? inks_.accent : inks_.card, alpha));
    const float pad = pill.height * buttonPaddingShare;
    float glyph = pill.height * buttonGlyphShare;
    float text = pill.height * buttonLabelShare;
    const float asked = glyphs_.advance(key, glyph) + pad + text_.measure(label, text);
    const float room = pill.width - 2.0f * pad;
    // A key bound in the button's place can have a long name.
    const float fitted = std::min(1.0f, room / asked);
    glyph *= fitted;
    text *= fitted;
    const float advance = glyphs_.advance(key, glyph);
    const float x = pill.centreX() - asked * fitted * 0.5f;
    const Colour ink = withAlpha(chosen ? inks_.onAccent : inks_.ink, alpha);
    glyphs_.paint(canvas, key, Point{x + advance * 0.5f, pill.centreY()}, glyph, ink);
    text_.drawCentred(canvas, label, Point{x + advance + pad * fitted, pill.centreY()}, text, ink);
}

void OnScreenKeyboardPainter::paintSettings(Canvas& canvas, const OnScreenKeyboard& keyboard,
                                            const KeyboardLayout& dock, float alpha) const {
    const KeyboardSettingsLayout card = layoutKeyboardSettings(dock);
    const float unit = dock.unit;
    const float text = settingSp * unit;
    const float pad = pillPaddingDp * unit;
    const float radius = keyCornerDp * unit;
    const auto centred = [&](std::string_view words, const Rect& box, Colour ink) {
        text_.drawCentred(canvas, words,
                          Point{box.centreX() - text_.measure(words, text) * 0.5f, box.centreY()},
                          text, withAlpha(ink, alpha));
    };
    canvas.fillRoundRect(onCanvas(card.panel), card.panelRadius, withAlpha(inks_.dock, alpha));
    text_.drawCentred(canvas, "Keyboard settings", Point{card.title.x + pad, card.title.centreY()},
                      text, withAlpha(inks_.ink, alpha));
    paintButton(canvas, "B", "Back", card.part(KeyboardSettingsPart::Toggle), false, alpha);

    constexpr std::array<std::string_view, keyboardSettingsRows> labels{"Size", "Layout",
                                                                        "Language"};
    for (std::size_t i = 0; i < keyboardSettingsRows; ++i) {
        const Rect& row = card.rows[i];
        if (static_cast<std::size_t>(keyboard.settingsRow()) == i) {
            canvas.fillRoundRect(onCanvas(row), radius, withAlpha(inks_.wheel, alpha));
            canvas.strokeRoundRect(onCanvas(row), radius, keyOutlineDp * unit,
                                   withAlpha(inks_.accent, alpha));
        }
        text_.drawCentred(canvas, labels[i], Point{row.x + pad, row.centreY()}, text,
                          withAlpha(inks_.ink, alpha));
    }

    const auto step = [&](KeyboardSettingsPart part, std::string_view sign, int by) {
        const Rect& box = card.part(part);
        canvas.fillRoundRect(onCanvas(box), radius, withAlpha(inks_.card, alpha));
        text_.drawInkCentred(canvas, sign, centreOf(box), settingStepSp * unit,
                             withAlpha(keyboard.resizes(by) ? inks_.ink : inks_.inkSoft, alpha));
    };
    step(KeyboardSettingsPart::Smaller, "-", -1);
    step(KeyboardSettingsPart::Larger, "+", 1);
    centred(std::to_string(keyboard.size()) + "%", card.value, inks_.ink);

    const auto option = [&](KeyboardSettingsPart part, std::string_view name, bool chosen) {
        const Rect& box = card.part(part);
        canvas.fillRoundRect(onCanvas(box), radius,
                             withAlpha(chosen ? inks_.accent : inks_.card, alpha));
        centred(name, box, chosen ? inks_.onAccent : inks_.ink);
    };
    const auto style = [&](KeyboardSettingsPart part, input::KeyboardStyle shown) {
        option(part, input::label(shown), keyboard.style() == shown);
    };
    style(KeyboardSettingsPart::DaisyWheel, input::KeyboardStyle::DaisyWheel);
    style(KeyboardSettingsPart::Regular, input::KeyboardStyle::Regular);
    const auto language = [&](KeyboardSettingsPart part, input::KeyboardLanguage shown) {
        option(part, input::label(shown), keyboard.language() == shown);
    };
    language(KeyboardSettingsPart::English, input::KeyboardLanguage::English);
    language(KeyboardSettingsPart::Turkish, input::KeyboardLanguage::Turkish);
}

void OnScreenKeyboardPainter::paintHints(Canvas& canvas, std::span<const HintPrompt> hints,
                                         const Rect& line, float unit, float alpha) const {
    const float width = hintRowWidth(glyphs_, text_, hints, unit);
    const float fitted = width > line.width ? unit * line.width / width : unit;
    paintHintRow(canvas, glyphs_, text_, hints, centreOf(line), fitted,
                 withAlpha(inks_.accent, alpha));
}

} // namespace opensu::ui
