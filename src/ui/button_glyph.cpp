#include "button_glyph.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

#include "input/keyboard_bindings.hpp"
#include "input/shortcuts.hpp"
#include "interface_text.hpp"
#include "interface_theme.hpp"
#include "theme/contrast.hpp"

namespace opensu::ui {
namespace {

// input_glyph_minus.xml and input_glyph_plus.xml, in their 24-unit viewport: a radius 10 ring
// stroked 1.5, and bars from 7.9 to 16.1 stroked 2 with round caps.
constexpr float vectorViewport = 24.0f;
constexpr float vectorRingRadius = 10.0f;
constexpr float vectorRingStroke = 1.5f;
constexpr float vectorBarHalf = 4.1f;
constexpr float vectorBarStroke = 2.0f;
// input_glyph_{a,b,x,y}.png, 96 px, measured at half alpha.
constexpr float pngRingOuter = 40.0f / 96.0f;
constexpr float pngRingStroke = 6.0f / 96.0f;
constexpr float pngCapHeight = 42.0f / 96.0f;

// lb_button.png and rb_button.png, 249 px: the outline spans 216 px, its large corner 85 px and
// the others 25 px, and the letters stand 56 px tall.
constexpr float shoulderSide = 216.0f / 249.0f;
constexpr float shoulderBigCorner = 85.0f / 216.0f;
constexpr float shoulderSmallCorner = 25.0f / 216.0f;
constexpr float shoulderStroke = 14.0f / 249.0f;
constexpr float shoulderCapHeight = 56.0f / 249.0f;
constexpr int cornerSegments = 12;

// A key cap is the ring's height, with the ring's stroke and cap height, and grows to fit a long
// label.
constexpr float capRoundness = 0.3f;
constexpr float capLabelPadding = 0.18f;

// A d-pad direction is the letter ring around a solid arrowhead, its tip this far from the centre
// and its base this wide, in ring radii.
constexpr float arrowReach = 0.5f;
constexpr float arrowHalfBase = 0.45f;

// Search, which no pad button has, is a magnifier: a lens up and left of the centre and a handle
// to the bottom right, in ring radii.
constexpr float lensRadius = 0.62f;
constexpr float lensOffset = 0.16f;
constexpr float handleReach = 0.95f;

// A TV remote's OK is a cap with the word, its Back an arrow turning back: the shaft's half length
// and the turn's radius, in ring radii.
constexpr std::string_view remoteOk = "OK";
constexpr std::string_view remoteBack = "BACK";
constexpr float returnReach = 0.42f;
constexpr float returnTurn = 0.26f;

// The four face buttons as a diamond: how far each sits from the centre, its radius, its stroke
// and the triangle on it, in boxes.
constexpr float faceReach = 0.29f;
constexpr float faceRadius = 0.17f;
constexpr float faceStroke = 0.035f;
constexpr float faceTriangle = 0.085f;

bool isShoulder(std::string_view key) {
    return key == "LB" || key == "RB" || key == "LT" || key == "RT";
}

/// The arrow's direction for a d-pad key, or (0, 0) for any other.
Point arrowOf(std::string_view key) {
    if (key == "UP") {
        return {0.0f, -1.0f};
    }
    if (key == "DOWN") {
        return {0.0f, 1.0f};
    }
    if (key == "LEFT") {
        return {-1.0f, 0.0f};
    }
    if (key == "RIGHT") {
        return {1.0f, 0.0f};
    }
    return {0.0f, 0.0f};
}

/// Which way from the diamond's centre a face button sits, or (0, 0) for any other key.
Point faceSideOf(std::string_view key) {
    if (key == "Y") {
        return {0.0f, -1.0f};
    }
    if (key == "A") {
        return {0.0f, 1.0f};
    }
    if (key == "X") {
        return {-1.0f, 0.0f};
    }
    if (key == "B") {
        return {1.0f, 0.0f};
    }
    return {0.0f, 0.0f};
}

/// Whether `key` has a glyph shape of its own; the rest (L3, GUIDE) draw as a cap with their name.
bool hasShape(std::string_view key) {
    const Point arrow = arrowOf(key);
    return key.size() == 1 || isShoulder(key) || key == "SEARCH" || key == remoteBack ||
           arrow.x != 0.0f || arrow.y != 0.0f;
}

void roundBar(Canvas& canvas, Point from, Point to, float stroke, Colour ink) {
    canvas.line(from, to, stroke, ink);
    canvas.fillCircle(from, stroke * 0.5f, ink);
    canvas.fillCircle(to, stroke * 0.5f, ink);
}

/// A full ring between `inner` and `outer`.
void ring(Canvas& canvas, Point centre, float inner, float outer, Colour ink) {
    canvas.ring(gpu2d::Ring{.centre = centre,
                            .inner = inner,
                            .outer = outer,
                            .startDegrees = 0.0f,
                            .endDegrees = 360.0f},
                ink);
}

/// The outline of a square of `side` about `centre` whose top corner on the `bigSide` has the large
/// radius, as points clockwise from the top-left.
std::vector<Point> shoulderOutline(Point centre, float side, bool bigOnLeft) {
    const float half = side * 0.5f;
    const float big = shoulderBigCorner * side;
    const float small = shoulderSmallCorner * side;
    // Radius per corner, clockwise from the top-left, and each corner's arc centre.
    const std::array<float, 4> radius{bigOnLeft ? big : small, bigOnLeft ? small : big, small,
                                      small};
    const std::array<Point, 4> corner{
        Point{centre.x - half, centre.y - half}, Point{centre.x + half, centre.y - half},
        Point{centre.x + half, centre.y + half}, Point{centre.x - half, centre.y + half}};
    const std::array<Point, 4> inward{Point{1.0f, 1.0f}, Point{-1.0f, 1.0f}, Point{-1.0f, -1.0f},
                                      Point{1.0f, -1.0f}};
    std::vector<Point> points;
    for (std::size_t i = 0; i < corner.size(); ++i) {
        const Point arc{corner[i].x + inward[i].x * radius[i],
                        corner[i].y + inward[i].y * radius[i]};
        // The arc starts at 180, 270, 0 and 90 degrees and turns a quarter clockwise.
        const float start = std::numbers::pi_v<float> * (1.0f + 0.5f * static_cast<float>(i));
        for (int step = 0; step <= cornerSegments; ++step) {
            const float angle = start + std::numbers::pi_v<float> * 0.5f *
                                            static_cast<float>(step) / cornerSegments;
            points.push_back(
                Point{arc.x + radius[i] * std::cos(angle), arc.y + radius[i] * std::sin(angle)});
        }
    }
    return points;
}

void paintShoulder(Canvas& canvas, gpu2d::ui::Typesetter& text, std::string_view key, Point centre,
                   float box, Colour ink) {
    const std::vector<Point> outline =
        shoulderOutline(centre, shoulderSide * box, key == "LB" || key == "LT");
    const float stroke = shoulderStroke * box;
    for (std::size_t i = 0; i < outline.size(); ++i) {
        roundBar(canvas, outline[i], outline[(i + 1) % outline.size()], stroke, ink);
    }
    const float letters = shoulderCapHeight * box / capHeightPerEm;
    const float width = text.measure(key, letters);
    text.drawCentred(canvas, key, Point{centre.x - width * 0.5f, centre.y}, letters, ink);
}

float capLabelSize(float box) {
    return pngCapHeight * box / capHeightPerEm;
}

float capWidth(gpu2d::ui::Typesetter& text, std::string_view label, float box) {
    return std::max(2.0f * pngRingOuter * box,
                    text.measure(label, capLabelSize(box)) + 2.0f * capLabelPadding * box);
}

/// `label` in a rounded outline the ring's height, as a key cap.
void paintCap(Canvas& canvas, gpu2d::ui::Typesetter& text, std::string_view label, Point centre,
              float box, Colour ink) {
    const float height = 2.0f * pngRingOuter * box;
    const float width = capWidth(text, label, box);
    const Rect cap{centre.x - width * 0.5f, centre.y - height * 0.5f, width, height};
    // The outline is drawn outside the cap's rectangle.
    const float stroke = pngRingStroke * box;
    canvas.strokeRoundRect(gpu2d::Rect{cap.x - stroke, cap.y - stroke, cap.width + 2.0f * stroke,
                                       cap.height + 2.0f * stroke},
                           cornerRadius(cap, capRoundness) + stroke, stroke, ink);
    const float size = capLabelSize(box);
    const float textWidth = text.measure(label, size);
    text.drawCentred(canvas, label, Point{centre.x - textWidth * 0.5f, centre.y}, size, ink);
}

void paintMagnifier(Canvas& canvas, Point centre, float box, Colour ink) {
    const float outer = pngRingOuter * box;
    const float stroke = pngRingStroke * box;
    const Point lens{centre.x - lensOffset * outer, centre.y - lensOffset * outer};
    const float radius = lensRadius * outer;
    ring(canvas, lens, radius - stroke, radius, ink);
    // The handle starts on the lens's rim, on its diagonal.
    const float rim = radius * std::numbers::sqrt2_v<float> * 0.5f;
    const float end = handleReach * outer * std::numbers::sqrt2_v<float> * 0.5f;
    roundBar(canvas, Point{lens.x + rim, lens.y + rim}, Point{centre.x + end, centre.y + end},
             1.5f * stroke, ink);
}

void paintReturn(Canvas& canvas, Point centre, float box, Colour ink) {
    const float outer = pngRingOuter * box;
    const float stroke = pngRingStroke * box;
    ring(canvas, centre, outer - stroke, outer, ink);
    const float reach = returnReach * outer;
    const float turn = returnTurn * outer;
    const float above = centre.y - turn;
    const float below = centre.y + turn;
    // The head points left at the end of the upper shaft, which bends round to the lower one.
    const float bend = centre.x + reach - turn;
    roundBar(canvas, Point{centre.x - reach * 0.5f, above}, Point{bend, above}, stroke, ink);
    canvas.ring(gpu2d::Ring{.centre = Point{bend, centre.y},
                            .inner = turn - stroke * 0.5f,
                            .outer = turn + stroke * 0.5f,
                            .startDegrees = -90.0f,
                            .endDegrees = 90.0f},
                ink);
    roundBar(canvas, Point{centre.x - reach * 0.5f, below}, Point{bend, below}, stroke, ink);
    canvas.triangle(Point{centre.x - reach - stroke, above},
                    Point{centre.x - reach * 0.4f, above - turn},
                    Point{centre.x - reach * 0.4f, above + turn}, ink);
}

void paintArrow(Canvas& canvas, Point direction, Point centre, float box, Colour ink) {
    const float outer = pngRingOuter * box;
    ring(canvas, centre, outer - pngRingStroke * box, outer, ink);
    const float reach = arrowReach * outer;
    const float half = arrowHalfBase * outer;
    // The base sits as far behind the centre as half the reach, so the head is centred.
    const Point tip{centre.x + direction.x * reach, centre.y + direction.y * reach};
    const Point base{centre.x - direction.x * reach * 0.5f, centre.y - direction.y * reach * 0.5f};
    const Point across{-direction.y * half, direction.x * half};
    canvas.triangle(tip, Point{base.x + across.x, base.y + across.y},
                    Point{base.x - across.x, base.y - across.y}, ink);
}

/// The four face buttons, each a circle holding a triangle that points outward; the one on `side`
/// is filled with its triangle cut out of it, the others are outlined.
void paintFaceDiamond(Canvas& canvas, Point side, Point centre, float box, Colour ink) {
    constexpr std::array<Point, 4> sides{Point{0.0f, -1.0f}, Point{1.0f, 0.0f}, Point{0.0f, 1.0f},
                                         Point{-1.0f, 0.0f}};
    const float radius = faceRadius * box;
    const Colour dark{0, 0, 0, ink.a};
    const Colour light{255, 255, 255, ink.a};
    const Colour cut =
        theme::contrast(tokenOf(ink), tokenOf(dark)) > theme::contrast(tokenOf(ink), tokenOf(light))
            ? dark
            : light;
    for (const Point& at : sides) {
        const Point button{centre.x + at.x * faceReach * box, centre.y + at.y * faceReach * box};
        if (at.x == side.x && at.y == side.y) {
            canvas.fillCircle(button, radius, ink);
        } else {
            ring(canvas, button, radius - faceStroke * box, radius, ink);
        }
        const Point across{-at.y * faceTriangle * box, at.x * faceTriangle * box};
        const float tip = faceTriangle * box;
        const float base = tip * 0.6f;
        canvas.triangle(Point{button.x + at.x * tip, button.y + at.y * tip},
                        Point{button.x - at.x * base + across.x, button.y - at.y * base + across.y},
                        Point{button.x - at.x * base - across.x, button.y - at.y * base - across.y},
                        at.x == side.x && at.y == side.y ? cut : ink);
    }
}

} // namespace

bool ButtonGlyphPainter::positions() const noexcept {
    return !padOnly_ && prompts_->facePositions;
}

bool ButtonGlyphPainter::keys() const noexcept {
    return !padOnly_ && prompts_->device.current() == input::Device::KeyboardMouse;
}

bool ButtonGlyphPainter::remote() const noexcept {
    return !padOnly_ && prompts_->device.current() == input::Device::Remote;
}

std::string_view ButtonGlyphPainter::shown(std::string_view key) const noexcept {
    if (!remote()) {
        return key;
    }
    return key == "A" ? remoteOk : key == "B" ? remoteBack : key;
}

void ButtonGlyphPainter::print(gpu2d::Fingerprint& out) const {
    out.add(keys());
    out.add(remote());
    out.add(positions());
}

std::optional<std::string> ButtonGlyphPainter::capLabel(std::string_view key) const {
    if (!keys()) {
        return std::nullopt;
    }
    return prompts_->shortcuts.keyLabelForGlyph(key);
}

float ButtonGlyphPainter::advance(std::string_view named, float box) const {
    const std::string_view key = shown(named);
    const std::optional<std::string> label = capLabel(key);
    if (!label && hasShape(key)) {
        return box;
    }
    // The slack around the ring that the square leaves, so a cap sits as a ring does.
    return capWidth(text_, label ? std::string_view{*label} : key, box) +
           (box - 2.0f * pngRingOuter * box);
}

void ButtonGlyphPainter::paint(Canvas& canvas, std::string_view named, Point centre, float box,
                               Colour ink) const {
    const std::string_view key = shown(named);
    if (const std::optional<std::string> label = capLabel(key)) {
        paintCap(canvas, text_, *label, centre, box, ink);
        return;
    }
    if (!hasShape(key)) {
        paintCap(canvas, text_, key, centre, box, ink);
        return;
    }
    if (const Point arrow = arrowOf(key); arrow.x != 0.0f || arrow.y != 0.0f) {
        paintArrow(canvas, arrow, centre, box, ink);
        return;
    }
    if (isShoulder(key)) {
        paintShoulder(canvas, text_, key, centre, box, ink);
        return;
    }
    if (key == remoteBack) {
        paintReturn(canvas, centre, box, ink);
        return;
    }
    if (key == "SEARCH") {
        paintMagnifier(canvas, centre, box, ink);
        return;
    }
    if (key == "-" || key == "+") {
        const float unit = box / vectorViewport;
        const float radius = vectorRingRadius * unit;
        const float half = vectorRingStroke * unit * 0.5f;
        ring(canvas, centre, radius - half, radius + half, ink);
        const float bar = vectorBarHalf * unit;
        const float stroke = vectorBarStroke * unit;
        roundBar(canvas, {centre.x - bar, centre.y}, {centre.x + bar, centre.y}, stroke, ink);
        if (key == "+") {
            roundBar(canvas, {centre.x, centre.y - bar}, {centre.x, centre.y + bar}, stroke, ink);
        }
        return;
    }
    if (const Point side = faceSideOf(key); positions() && (side.x != 0.0f || side.y != 0.0f)) {
        paintFaceDiamond(canvas, side, centre, box, ink);
        return;
    }
    const float outer = pngRingOuter * box;
    ring(canvas, centre, outer - pngRingStroke * box, outer, ink);
    const float letter = pngCapHeight * box / capHeightPerEm;
    const float width = text_.measure(key, letter);
    text_.drawCentred(canvas, key, Point{centre.x - width * 0.5f, centre.y}, letter, ink);
}

} // namespace opensu::ui
