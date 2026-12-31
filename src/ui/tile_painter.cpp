#include "tile_painter.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/text_fit.hpp"
#include "interface_theme.hpp"
#include "progress_spinner.hpp"
#include "settled_lines.hpp"
#include "theme/contrast.hpp"

namespace opensu::ui {

/// The constants iiSU's tx2.a and tx2.b switch on the dark flag.
struct ChromeVariant {
    float k;
    float j;
    float glowStroke;
    float glowBlur;
    float glowAlpha;
    float glowCap;
    float edge;
    float focusedEdge;
    float shadowBlur;
    float shadowAlpha;
};

namespace {

/// The words of a bare tile on a light scene.
constexpr Colour bareDarkInk = unpack(0x221a28);

constexpr ChromeVariant darkChrome{0.92f, 0.82f, 0.72f, 0.56f, 0.14f,
                                   0.2f,  0.34f, 0.46f, 1.75f, 0.16f};
constexpr ChromeVariant lightChrome{1.65f, 1.0f,  0.82f, 0.64f, 0.18f,
                                    0.28f, 0.58f, 0.72f, 2.0f,  0.13f};

// iiSU xe4.h: default focus ring stops, evenly spaced.
constexpr std::array<Colour, 10> ringStops{
    Colour{0x71, 0xE0, 0xFF, 255}, Colour{0x20, 0xDE, 0xFF, 255}, Colour{0x2C, 0x88, 0xFF, 255},
    Colour{0x77, 0x47, 0xFF, 255}, Colour{0xC5, 0x6E, 0xFF, 255}, Colour{0xC5, 0x6E, 0xFF, 255},
    Colour{0x77, 0x47, 0xFF, 255}, Colour{0x2C, 0x88, 0xFF, 255}, Colour{0x20, 0xDE, 0xFF, 255},
    Colour{0x71, 0xE0, 0xFF, 255},
};
// iiSU nx2.j: the ring under the chrome is inset 1.7 frames, the one above 0.9.
constexpr float ringUnderInset = 1.7f;
constexpr float ringOverInset = 0.9f;

// The grey over a game that is not installed: enough to take the colour out of its art and leave
// it readable.
constexpr Colour greyDark{0x3A, 0x3A, 0x40, 0xFF};
constexpr Colour greyLight{0xB4, 0xB4, 0xBA, 0xFF};
constexpr float greyWash = 0.62f;

/// The most of a tile's short side a game's own icon takes.
constexpr float iconShare = 0.6f;
// iiSU nx2.u: no-art letter is #66FFFFFF, clamp(0.34 min, 34, 92) px.
constexpr Colour fallbackInk{0xFF, 0xFF, 0xFF, 0x66};

// A console with no platform colours of its own: iiSU's prompt ink, lightened.
constexpr Colour consoleFrom{0x8A, 0x82, 0x9C, 255};
constexpr Colour consoleTo{0x4D, 0x46, 0x55, 255};
constexpr Colour consoleDarkInk{0x2B, 0x27, 0x33, 255};
constexpr Colour consoleDepth{0x1B, 0x17, 0x26, 255};
constexpr float consoleDeepen = 0.45f;

/// A launcher's card gradient, from its brand's colours.
struct Brand {
    Icon icon;
    Colour from;
    Colour to;
};
constexpr std::array<Brand, 6> brands{
    Brand{Icon::Steam, Colour{0x2A, 0x47, 0x5E, 255}, Colour{0x1B, 0x28, 0x38, 255}},
    Brand{Icon::Epic, Colour{0x3A, 0x3A, 0x3F, 255}, Colour{0x16, 0x16, 0x1A, 255}},
    Brand{Icon::Gog, Colour{0x86, 0x32, 0x8A, 255}, Colour{0x4A, 0x1A, 0x4D, 255}},
    // The player's own games: the penguin's amber, a Windows blue, a macOS graphite.
    Brand{Icon::Linux, Colour{0xC2, 0x84, 0x14, 255}, Colour{0x5E, 0x3C, 0x0A, 255}},
    Brand{Icon::Windows, Colour{0x1C, 0x74, 0xC8, 255}, Colour{0x0B, 0x36, 0x6E, 255}},
    Brand{Icon::MacOs, Colour{0x6E, 0x74, 0x7E, 255}, Colour{0x30, 0x34, 0x3A, 255}},
};
// Giveaways' card: a warm red apart from the stores.
constexpr Colour giveawaysFrom{0xB8, 0x3A, 0x52, 255};
constexpr Colour giveawaysTo{0x5E, 0x1C, 0x33, 255};
// Friends' card: a green of its own.
constexpr Colour friendsFrom{0x2E, 0x8B, 0x6E, 255};
constexpr Colour friendsTo{0x12, 0x43, 0x3A, 255};
// The Add tile's outline: its width, and its dashes and the gaps between as many of those; how far
// it is lighter than its words.
constexpr float dashWidthShare = 0.016f;
constexpr float dashLength = 4.0f;
constexpr float dashGap = 3.0f;
constexpr float dashAlpha = 0.6f;
/// The plus's bars against its side.
constexpr float plusBar = 0.11f;
// The player's folders: a violet apart from the stores and Giveaways.
constexpr Colour folderFrom{0x7A, 0x5C, 0xC8, 255};
constexpr Colour folderTo{0x36, 0x27, 0x6A, 255};
// A badge's disc, dark so a white logo reads over any cover.
constexpr Colour badgeDisc{0x16, 0x13, 0x1E, 200};
constexpr float badgeLogo = 0.62f;
// openSU's own: initials fill most of a logo's square.
constexpr float runnerLetterSize = 0.8f;
// A ring round a runner badge for another openSU's game, a tenth of the badge wide.
constexpr float remoteRing = 0.1f;
constexpr Colour remoteInk{0x48, 0xE0, 0xFF, 255};
/// The update arrow against the badge's radius: half its length, its shaft, its head.
constexpr float updateArrowReach = 0.55f;
constexpr float updateArrowWidth = 0.22f;
constexpr float updateArrowHead = 0.42f;
/// An install's ring against the content's short side, its width against its radius, the ring still
/// to fill, and the wash the art is dimmed by.
constexpr float installRing = 0.22f;
constexpr float installRingWidth = 0.22f;
constexpr float installTrack = 0.28f;
constexpr float installDim = 0.55f;
constexpr Colour installWash{0x08, 0x08, 0x10, 255};
/// The play triangle's half height against the badge's radius.
constexpr float playArrowReach = 0.45f;
constexpr Colour playingInk{0x16, 0x13, 0x1E, 255};
// A folder card's mark is a quarter of the card; the library glyph is four tiles of it.
constexpr float markSide = 0.26f;
// A console's drawing is the card's picture, so it is drawn larger than a store's logo.
constexpr float consoleMarkSide = 0.36f;
// A photo card's console fills the card edge to edge; most of its glow margin runs off.
constexpr float photoBleed = 1.06f;
// A photo card's name and count stand this far above the card's bottom edge.
constexpr float photoLabelInset = 0.07f;
// Their outline, as a share of each one's size, so they read on any part of the photo.
constexpr float photoOutline = 0.09f;
// Their outline's colour.
constexpr Colour photoEdge{0, 0, 0, 230};
// The most of a card's height its mark, name and count take together.
constexpr float blockMost = 0.86f;
constexpr float markGap = 0.05f;
constexpr float glyphTile = 0.44f;
// A label tile's card, as shares of its short side: its corners, the shade under it, and the
// picture's margin and the name's strip; the name's line as a share of the strip.
constexpr float labelCorner = 0.10f;
constexpr float labelDrop = 0.035f;
constexpr float labelShade = 0.19f;
constexpr float labelInset = 0.045f;
constexpr float labelStrip = 0.19f;
constexpr float labelLine = 0.72f;
// A channel tile with no art reads its game's name: the line's height and the side inset as
// shares of the cell's short side, the most lines, and how far the edge colour is darkened.
constexpr float channelNameLine = 0.16f;
constexpr float channelNameInset = 0.12f;
constexpr std::size_t channelNameLines = 3;
constexpr float channelNameDepth = 0.45f;

struct Stop {
    float at;
    Colour colour;
};

Colour alphaColour(int r, int g, int b, float alpha) noexcept {
    return Colour{static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g),
                  static_cast<std::uint8_t>(b),
                  static_cast<std::uint8_t>(std::lround(std::clamp(alpha, 0.0f, 1.0f) * 255.0f))};
}

Colour sample(std::span<const Stop> stops, float t) noexcept {
    const float c = std::clamp(t, 0.0f, 1.0f);
    for (std::size_t i = 1; i < stops.size(); ++i) {
        if (c <= stops[i].at) {
            const float span = std::max(stops[i].at - stops[i - 1].at, 1e-6f);
            return mix(stops[i - 1].colour, stops[i].colour, (c - stops[i - 1].at) / span);
        }
    }
    return stops.back().colour;
}

/// Position along the top-left to bottom-right diagonal of `rect`, 0 to 1.
float diagonal(const Rect& rect, Point point) noexcept {
    return ((point.x - rect.x) + (point.y - rect.y)) / std::max(rect.width + rect.height, 1.0f);
}

/// What is written on a tile without a body, which stands on the scene.
Colour bareInk(const TileVisual& tile) noexcept {
    return tile.dark ? white : bareDarkInk;
}

} // namespace

gpu2d::Rect coverSource(float width, float height, const Rect& target) noexcept {
    const float sourceWidth = std::max(width, 1.0f);
    const float sourceHeight = std::max(height, 1.0f);
    const float targetAspect = std::max(target.width, 1.0f) / std::max(target.height, 1.0f);
    const float sourceAspect = sourceWidth / sourceHeight;
    // iiSU e01.k: keep the full side the target's aspect allows, centred.
    const float cropWidth = sourceAspect > targetAspect ? sourceHeight * targetAspect : sourceWidth;
    const float cropHeight =
        sourceAspect > targetAspect ? sourceHeight : sourceWidth / targetAspect;
    return gpu2d::Rect{(sourceWidth - cropWidth) * 0.5f, (sourceHeight - cropHeight) * 0.5f,
                       cropWidth, cropHeight};
}

std::uint64_t TileVisual::fingerprint() const noexcept {
    gpu2d::Fingerprint fold;
    for (const float each :
         {rect.x, rect.y, rect.width, rect.height, cell, dp, scale, alpha, ringDegrees}) {
        fold.add(each);
    }
    for (const bool each : {focused, selectionRing, chrome, placeholder, dark, runnerRemote, greyed,
                            update, playing, suspended, loading}) {
        fold.add(each);
    }
    for (const void* each :
         {static_cast<const void*>(art), static_cast<const void*>(icon),
          static_cast<const void*>(platform), static_cast<const void*>(runnerPicture)}) {
        fold.add(each);
    }
    for (const std::string_view each : {console, title, caption, runnerLetters}) {
        fold.add(each);
    }
    fold.add(corners.has_value());
    fold.add(corners.value_or(0.0f));
    fold.add(outline.has_value());
    fold.add(outline.value_or(Colour{}));
    fold.add(installing.has_value());
    fold.add(installing.value_or(0));
    fold.add(kind);
    fold.add(logo);
    fold.add(runner);
    fold.add(seconds);
    return fold.value();
}

void TilePainter::paint(Canvas& canvas, const TileVisual& tile) {
    paintRing(canvas, tile, false);
    paintBody(canvas, tile);
    paintRing(canvas, tile, true);
}

void TilePainter::paintRing(Canvas& canvas, const TileVisual& tile, bool over) const {
    if (tile.alpha <= 0.0f || !tile.focused || !tile.selectionRing ||
        tiles_.style != theme::TileStyle::Glass) {
        return;
    }
    // iiSU nx2.j: the canvas is scaled about the tile centre.
    const PanelScope scaled{canvas, Point{tile.rect.centreX(), tile.rect.centreY()}, tile.scale};
    paintRing(canvas, tileGeometry(tile.rect, tile.cell, tile.dp),
              {over ? ringOverInset : ringUnderInset, tile.ringDegrees, tile.alpha});
}

void TilePainter::paintBody(Canvas& canvas, const TileVisual& tile) {
    if (tile.alpha <= 0.0f) {
        return;
    }
    TileGeometry geometry = tileGeometry(tile.rect, tile.cell, tile.dp);
    geometry.contentRadius = tile.corners.value_or(geometry.contentRadius);
    const PanelScope scaled{canvas, Point{tile.rect.centreX(), tile.rect.centreY()}, tile.scale};
    if (tile.kind == TileKind::Add && !tile.placeholder) {
        paintAdd(canvas, tile, geometry);
        return;
    }
    if (!tile.chrome) {
        paintContent(canvas, tile, geometry);
        return;
    }
    if (tiles_.style == theme::TileStyle::Channel) {
        paintChannel(canvas, tile, geometry);
        return;
    }
    if (tiles_.style == theme::TileStyle::Label) {
        paintLabel(canvas, tile, geometry);
        return;
    }
    const ChromeVariant& variant = tile.dark ? darkChrome : lightChrome;
    paintShadow(canvas, geometry, variant, tile.alpha);
    paintChrome(canvas, geometry, variant, tile.focused && tile.selectionRing, tile.alpha);
    if (!tile.placeholder) {
        paintContent(canvas, tile, geometry);
    }
}

void TilePainter::paintChannel(Canvas& canvas, const TileVisual& tile,
                               const TileGeometry& geometry) {
    const float alpha = tile.alpha;
    const RoundRect body{geometry.outer, geometry.outerRadius};
    const float stroke = std::max(geometry.outerStroke, 1.0f);
    const RoundRect rim{body.rect, body.radius};
    if (tile.placeholder) {
        // An empty slot: a faint well, darker along its top as if pressed in.
        const Colour well = withAlpha(colourOf(tiles_.well), alpha);
        fillRoundRect(canvas, body, [well](Point, float) {
            return well;
        });
        const Rect& r = body.rect;
        const Colour shade = withAlpha(colourOf(tiles_.edge), 0.55f * alpha);
        strokeSoft(canvas, rim.grown(-0.5f * stroke), stroke, stroke, rim,
                   [shade, &r](Point point, float) {
                       const float t =
                           std::clamp((point.y - r.y) / std::max(r.height, 1.0f), 0.0f, 1.0f);
                       return withAlpha(shade, 1.0f - 0.7f * t);
                   });
        return;
    }
    // A soft shadow under the body.
    RoundRect shadow = body.grown(0.5f * stroke);
    shadow.rect.y += 1.6f * stroke;
    const Colour dark = alphaColour(0, 0, 0, 0.12f * alpha);
    fillSoft(canvas, shadow, std::max(3.0f * geometry.dp, 2.4f * stroke), [dark](Point, float) {
        return dark;
    });
    // The body, white at the top and a touch greyer at its foot.
    const Colour top = withAlpha(colourOf(tiles_.body), alpha);
    const Colour foot = withAlpha(mix(colourOf(tiles_.body), colourOf(tiles_.edge), 0.25f), alpha);
    const Rect& r = body.rect;
    fillRoundRect(canvas, body, [top, foot, &r](Point point, float) {
        return mix(top, foot, std::clamp((point.y - r.y) / std::max(r.height, 1.0f), 0.0f, 1.0f));
    });
    paintContent(canvas, tile, geometry);
    // Gloss over the upper half: white fading out downwards.
    const Colour gloss = alphaColour(255, 255, 255, 0.18f * alpha);
    fillRoundRect(canvas, RoundRect{Rect{r.x, r.y, r.width, r.height * 0.5f}, body.radius},
                  [gloss, &r](Point point, float) {
                      const float t =
                          std::clamp((point.y - r.y) / std::max(r.height * 0.5f, 1.0f), 0.0f, 1.0f);
                      return withAlpha(gloss, 1.0f - t);
                  });
    const Colour edge = withAlpha(colourOf(tiles_.edge), alpha);
    strokeSoft(canvas, rim.grown(-0.5f * stroke), stroke, 0.0f, rim, [edge](Point, float) {
        return edge;
    });
    if (tile.focused) {
        paintOutline(canvas, body, stroke, outlineOf(tile));
    }
}

void TilePainter::paintLabel(Canvas& canvas, const TileVisual& tile, TileGeometry geometry) {
    if (tile.placeholder) {
        return;
    }
    const Rect& card = geometry.outer;
    const float side = std::min(card.width, card.height);
    const RoundRect body{card, side * labelCorner};
    RoundRect drop = body;
    drop.rect.y += side * labelDrop;
    const auto flat = [&canvas](const RoundRect& shape, Colour colour) {
        fillRoundRect(canvas, shape, [colour](Point, float) {
            return colour;
        });
    };
    flat(drop, alphaColour(0, 0, 0, labelShade * tile.alpha));
    flat(body, withAlpha(colourOf(tile.focused ? tiles_.focus : tiles_.body), tile.alpha));

    const float inset = side * labelInset;
    const float strip = side * labelStrip;
    geometry.content = Rect{card.x + inset, card.y + inset, card.width - 2.0f * inset,
                            card.height - inset - strip};
    geometry.contentRadius = std::max(body.radius - inset, 0.0f);
    // The name is the strip's, and the card itself is the frame.
    TileVisual shown = tile;
    shown.title = {};
    shown.caption = {};
    if (tile.kind == TileKind::Game) {
        shown.platform = nullptr;
        if (tile.art == nullptr) {
            flat(RoundRect{geometry.content, geometry.contentRadius},
                 withAlpha(colourOf(tiles_.well), tile.alpha));
        }
    }
    paintContent(canvas, shown, geometry);

    const float size = text_.sizeForLineHeight(strip * labelLine);
    const Colour ink = withAlpha(tile.focused ? labelFocusInk_ : labelInk_, tile.alpha);
    const float left = card.x + 1.6f * inset;
    const float room = card.width - 3.2f * inset;
    text_.drawCentred(canvas, gpu2d::ui::fitted(text_, tile.title, room, size),
                      Point{left, card.bottom() - strip * 0.5f}, size, ink);
}

void TilePainter::paintAdd(Canvas& canvas, const TileVisual& tile, const TileGeometry& geometry) {
    const RoundRect edge = tile.chrome ? RoundRect{geometry.outer, geometry.outerRadius}
                                       : RoundRect{geometry.content, geometry.contentRadius};
    const Colour ink = tile.chrome ? accentInk_ : bareInk(tile);
    const float width =
        std::max(std::min(edge.rect.width, edge.rect.height) * dashWidthShare, 1.0f);
    strokeDashed(canvas, edge.grown(-0.5f * width),
                 Dashes{.width = width, .dash = width * dashLength, .gap = width * dashGap},
                 withAlpha(ink, tile.alpha * dashAlpha));
    paintBlock(canvas, tile, geometry.content, ink);
    if (tile.focused && tiles_.style != theme::TileStyle::Glass) {
        paintOutline(canvas, edge, std::max(geometry.outerStroke, 1.0f), outlineOf(tile));
    }
}

Colour TilePainter::outlineOf(const TileVisual& tile) const {
    return withAlpha(tile.outline.value_or(colourOf(tiles_.focus)), tile.alpha);
}

void TilePainter::paintOutline(Canvas& canvas, const RoundRect& body, float stroke,
                               Colour focus) const {
    const float width = 1.8f * stroke;
    const RoundRect ring = body.grown(1.2f * stroke + 0.5f * width);
    const RoundRect reach = ring.grown(4.0f * width);
    strokeSoft(canvas, ring, 3.0f * width, 2.0f * width, reach, [focus](Point, float) {
        return withAlpha(focus, 0.3f);
    });
    strokeSoft(canvas, ring, width, 0.0f, reach, [focus](Point, float) {
        return focus;
    });
}

void TilePainter::paintShadow(Canvas& canvas, const TileGeometry& geometry,
                              const ChromeVariant& variant, float alpha) const {
    // iiSU tx2.b.
    const float stroke = geometry.outerStroke;
    const float blur = std::max(2.5f * geometry.dp, stroke * variant.shadowBlur);
    const float spread = std::max(0.75f * geometry.dp, 1.25f * stroke);
    const float offsetY = std::max(1.25f * geometry.dp, 2.1f * stroke);
    const Colour shadow = alphaColour(0, 0, 0, variant.shadowAlpha * alpha);
    RoundRect shape{geometry.outer, geometry.outerRadius};
    shape = shape.grown(spread);
    shape.rect.y += offsetY;
    fillSoft(canvas, shape, blur, [shadow](Point, float) {
        return shadow;
    });
}

void TilePainter::paintRing(Canvas& canvas, const TileGeometry& geometry, const Ring& ring) const {
    const auto [inset, degrees, alpha] = ring;
    // iiSU tw2.b: outer round rect to a rect inset frame x k at the content radius.
    const RoundRect outer{geometry.outer, geometry.outerRadius};
    const float by = geometry.frameWidth * inset;
    const RoundRect inner{Rect{geometry.outer.x + by, geometry.outer.y + by,
                               std::max(geometry.outer.width - by * 2.0f, 0.0f),
                               std::max(geometry.outer.height - by * 2.0f, 0.0f)},
                          geometry.contentRadius};
    const float cx = geometry.outer.centreX();
    const float cy = geometry.outer.centreY();
    const float turn = degrees * std::numbers::pi_v<float> / 180.0f;
    // A sweep gradient sampled per vertex; edges are cut fine enough to follow it.
    fillBand(
        canvas, outer, inner,
        [cx, cy, turn, alpha](Point point, float) {
            const float twoPi = 2.0f * std::numbers::pi_v<float>;
            float angle = std::atan2(point.y - cy, point.x - cx) - turn;
            angle = std::fmod(std::fmod(angle, twoPi) + twoPi, twoPi);
            const float position = angle / twoPi * static_cast<float>(ringStops.size() - 1);
            const auto low = static_cast<std::size_t>(position);
            const std::size_t high = std::min(low + 1, ringStops.size() - 1);
            return withAlpha(
                mix(ringStops[low], ringStops[high], position - static_cast<float>(low)), alpha);
        },
        Tessellation{12, 24});
}

void TilePainter::paintChrome(Canvas& canvas, const TileGeometry& geometry,
                              const ChromeVariant& variant, bool focused, float alpha) const {
    const float chromeK = variant.k;
    const float chromeJ = variant.j;
    // iiSU tx2.a ("Grid.gradientChrome").
    const Rect& outer = geometry.outer;
    const RoundRect clip{outer, geometry.outerRadius};
    const float dp = geometry.dp;
    const float frame = geometry.frameWidth;
    const float stroke = geometry.outerStroke;
    const RoundRect strokeRect{Rect{outer.x + stroke * 0.5f, outer.y + stroke * 0.5f,
                                    outer.width - stroke, outer.height - stroke},
                               std::max(geometry.outerRadius - 1.4f * dp, 0.0f)};

    // 1. A diagonal white gradient, once blurred and once crisp.
    const std::array<Stop, 4> sheen{
        Stop{0.0f, alphaColour(255, 255, 255, 0.24f * chromeK)},
        Stop{0.3f, alphaColour(254, 238, 255, 0.11f * chromeK)},
        Stop{0.55f, alphaColour(254, 244, 255, 0.16f * chromeK)},
        Stop{1.0f, alphaColour(255, 255, 255, 0.20f * chromeK)},
    };
    const auto sheenAt = [&sheen, &outer, alpha](Point point, float) {
        return withAlpha(sample(sheen, diagonal(outer, point)), alpha);
    };
    strokeSoft(canvas, strokeRect, std::clamp(1.02f * frame, 3.8f * dp, 10.0f * dp),
               std::clamp(0.72f * frame, 2.8f * dp, 7.2f * dp), clip, sheenAt);
    strokeSoft(canvas, strokeRect, std::clamp(1.18f * stroke, 1.2f * dp, 2.9f * dp), 0.0f, clip,
               sheenAt);

    // 2. Two radial glints, bottom-right and top-left, centres 4% in (iiSU tx2.java:191-193).
    const float reach = 0.9f * std::min(outer.width, outer.height);
    const std::array<Stop, 3> warm{
        Stop{0.0f, alphaColour(0x6E, 0xEC, 0xFF, 0.1f * chromeJ)},
        Stop{0.5f, alphaColour(0x75, 0xB7, 0xB5, 0.05f * chromeJ)},
        Stop{1.0f, alphaColour(0x53, 0xA6, 0xA0, 0.0f)},
    };
    const std::array<Stop, 3> cool{
        Stop{0.0f, alphaColour(0x67, 0x4F, 0xDD, 0.105f * chromeJ)},
        Stop{0.5f, alphaColour(0x67, 0x4F, 0xDD, 0.05f * chromeJ)},
        Stop{1.0f, alphaColour(0x67, 0x4F, 0xDD, 0.0f)},
    };
    const Point bottomRight{outer.right() - outer.width * 0.04f,
                            outer.bottom() - outer.height * 0.04f};
    const Point topLeft{outer.x + outer.width * 0.04f, outer.y + outer.height * 0.04f};
    const float glint = std::clamp(0.85f * stroke, dp, 2.2f * dp);
    for (const auto& [centre, stops] : {std::pair{bottomRight, std::span<const Stop>{warm}},
                                        std::pair{topLeft, std::span<const Stop>{cool}}}) {
        strokeSoft(
            canvas, strokeRect, glint, 0.0f, clip,
            [centre, stops, reach, alpha](Point point, float) {
                const float distance = std::hypot(point.x - centre.x, point.y - centre.y);
                return withAlpha(sample(stops, distance / reach), alpha);
            },
            Tessellation{8, 8});
    }

    // 3. A soft white glow just outside the content rect.
    const float glowAlpha = std::min(variant.glowAlpha * chromeK, variant.glowCap);
    const RoundRect glow = RoundRect{geometry.content, geometry.contentRadius}.grown(
        std::max(0.38f * frame, 1.6f * dp));
    const Colour glowColour = alphaColour(255, 255, 255, glowAlpha * alpha);
    strokeSoft(canvas, glow, std::clamp(frame * variant.glowStroke, 3.4f * dp, 8.2f * dp),
               std::clamp(frame * variant.glowBlur, 2.6f * dp, 6.5f * dp), clip,
               [glowColour](Point, float) {
                   return glowColour;
               });

    // 4. A crisp white edge; 5. a second, stronger one when focused.
    const Colour edge = alphaColour(255, 255, 255, variant.edge * alpha);
    strokeSoft(canvas, strokeRect, std::clamp(stroke, dp, 2.25f * dp), 0.0f, clip,
               [edge](Point, float) {
                   return edge;
               });
    if (focused) {
        const Colour bright = alphaColour(255, 255, 255, variant.focusedEdge * alpha);
        strokeSoft(canvas, strokeRect, std::clamp(1.18f * stroke, 1.3f * dp, 2.4f * dp), 0.0f, clip,
                   [bright](Point, float) {
                       return bright;
                   });
    }
}

void TilePainter::paintContent(Canvas& canvas, const TileVisual& tile,
                               const TileGeometry& geometry) {
    const Rect& content = geometry.content;
    const Colour tint = withAlpha(white, tile.alpha);
    if (tile.kind == TileKind::Console) {
        const gpu2d::Texture* card = consoleArt_.look(tile.console) == CardLook::Tile
                                         ? consoleArt_.card(tile.console, 0)
                                         : nullptr;
        if (card != nullptr) {
            // A tile card is the whole tile: it carries the glyph and its own frame.
            drawTextureRound(canvas, RoundRect{content, geometry.contentRadius}, card->view(),
                             coverSource(static_cast<float>(card->width()),
                                         static_cast<float>(card->height()), content),
                             tint);
            return;
        }
        // The card is the platform's colours deepened, so its frame stands out and white reads.
        const Colour from = tile.platform != nullptr ? mix(unpack(tile.platform->strokeFrom),
                                                           consoleDepth, consoleDeepen)
                                                     : consoleFrom;
        const Colour to = tile.platform != nullptr
                              ? mix(unpack(tile.platform->strokeTo), consoleDepth, consoleDeepen)
                              : consoleTo;
        paintCard(canvas, tile, content, from, to);
        if (tile.platform != nullptr) {
            paintFrame(canvas, content, *tile.platform, tile.console, tile.alpha);
        }
        return;
    }
    if (tile.kind == TileKind::Launcher) {
        const auto brand = std::ranges::find_if(brands, [&tile](const Brand& candidate) {
            return tile.logo && candidate.icon == *tile.logo;
        });
        paintCard(canvas, tile, content, brand != brands.end() ? brand->from : consoleFrom,
                  brand != brands.end() ? brand->to : consoleTo);
        return;
    }
    if (tile.kind == TileKind::Giveaways) {
        paintCard(canvas, tile, content, giveawaysFrom, giveawaysTo);
        return;
    }
    if (tile.kind == TileKind::Friends) {
        paintCard(canvas, tile, content, friendsFrom, friendsTo);
        return;
    }
    if (tile.kind == TileKind::Folder) {
        paintCard(canvas, tile, content, folderFrom, folderTo);
        return;
    }
    if (tile.platform != nullptr) {
        // iiSU g24.e: art clipped at the larger art radius, then the platform frame over it.
        const FrameGeometry frame = frameGeometry(content);
        if (tile.art != nullptr) {
            drawTextureRound(canvas, RoundRect{content, frame.artRadius}, tile.art->view(),
                             coverSource(static_cast<float>(tile.art->width()),
                                         static_cast<float>(tile.art->height()), content),
                             tint);
        } else {
            paintFallback(canvas, tile, content);
        }
        paintFrame(canvas, content, *tile.platform, tile.console, tile.alpha);
    } else if (tile.art != nullptr) {
        // iiSU nx2.l: a cover crop into the content rect at the content radius.
        drawTextureRound(canvas, RoundRect{content, geometry.contentRadius}, tile.art->view(),
                         coverSource(static_cast<float>(tile.art->width()),
                                     static_cast<float>(tile.art->height()), content),
                         tint);
    } else {
        paintFallback(canvas, tile, content);
    }
    if (tile.greyed) {
        const RoundRect whole{content, geometry.contentRadius};
        fillRoundRect(canvas, whole, [&tile](Point, float) {
            return withAlpha(tile.dark ? greyDark : greyLight, tile.alpha * greyWash);
        });
    }
    if (tile.installing) {
        paintInstalling(canvas, tile, RoundRect{content, geometry.contentRadius});
    }
    paintRunner(canvas, tile, content);
    if (tile.update && !tile.installing) {
        paintUpdate(canvas, tile, content);
    }
    if (tile.playing) {
        paintPlaying(canvas, tile, content);
    } else if (tile.suspended) {
        paintSuspended(canvas, tile, content);
    }
}

void TilePainter::paintInstalling(Canvas& canvas, const TileVisual& tile,
                                  const RoundRect& content) const {
    constexpr float wholeTurn = 360.0f;
    constexpr float wholePercent = 100.0f;
    constexpr float top = -90.0f;
    fillRoundRect(canvas, content, [&tile](Point, float) {
        return withAlpha(installWash, tile.alpha * installDim);
    });
    const Point centre{content.rect.centreX(), content.rect.centreY()};
    const float outer = std::min(content.rect.width, content.rect.height) * installRing;
    const float inner = outer * (1.0f - installRingWidth);
    canvas.ring({centre, inner, outer, 0.0f, wholeTurn},
                withAlpha(white, tile.alpha * installTrack));
    const float done = static_cast<float>(tile.installing.value_or(0)) / wholePercent;
    if (done > 0.0f) {
        canvas.ring({centre, inner, outer, top, top + wholeTurn * std::min(done, 1.0f)},
                    withAlpha(white, tile.alpha));
    }
}

void TilePainter::paintPlaying(Canvas& canvas, const TileVisual& tile, const Rect& content) const {
    const Rect badge = playingBadge(content);
    const Point centre{badge.centreX(), badge.centreY()};
    const float r = badge.width * 0.5f;
    canvas.fillCircle(centre, r, withAlpha(remoteInk, tile.alpha));
    // A play triangle, nudged right so it looks centred.
    const Colour ink = withAlpha(playingInk, tile.alpha);
    const float reach = r * playArrowReach;
    canvas.triangle(Point{centre.x - reach * 0.7f, centre.y - reach},
                    Point{centre.x - reach * 0.7f, centre.y + reach},
                    Point{centre.x + reach * 1.1f, centre.y}, ink);
}

void TilePainter::paintSuspended(Canvas& canvas, const TileVisual& tile, const Rect& content) {
    const Rect badge = playingBadge(content);
    const Point centre{badge.centreX(), badge.centreY()};
    canvas.fillCircle(centre, badge.width * 0.5f, withAlpha(remoteInk, tile.alpha));
    const int pixels = std::max(static_cast<int>(std::lround(badge.width * badgeLogo)), 1);
    const auto side = static_cast<float>(pixels);
    if (const gpu2d::Texture* moon = icons_.mask(Icon::QuickMoon, pixels)) {
        canvas.image(moon->view(), wholeOf(*moon),
                     gpu2d::Rect{std::round(centre.x - side * 0.5f),
                                 std::round(centre.y - side * 0.5f), side, side},
                     withAlpha(playingInk, tile.alpha));
    }
}

void TilePainter::paintUpdate(Canvas& canvas, const TileVisual& tile, const Rect& content) const {
    const Rect badge = updateBadge(content);
    const Point centre{badge.centreX(), badge.centreY()};
    const float r = badge.width * 0.5f;
    canvas.fillCircle(centre, r, withAlpha(badgeDisc, tile.alpha));
    // A down arrow: the shaft, then the head below it.
    const Colour ink = withAlpha(white, tile.alpha);
    const float head = r * updateArrowHead;
    canvas.line(Point{centre.x, centre.y - r * updateArrowReach},
                Point{centre.x, centre.y + r * updateArrowReach - head}, r * updateArrowWidth, ink);
    canvas.triangle(Point{centre.x - head, centre.y + r * updateArrowReach - head},
                    Point{centre.x + head, centre.y + r * updateArrowReach - head},
                    Point{centre.x, centre.y + r * updateArrowReach}, ink);
}

void TilePainter::paintRunner(Canvas& canvas, const TileVisual& tile, const Rect& content) {
    if (!tile.runner && tile.runnerPicture == nullptr && tile.runnerLetters.empty()) {
        return;
    }
    const Rect badge = runnerBadge(content);
    const Point centre{badge.centreX(), badge.centreY()};
    if (tile.runnerRemote) {
        canvas.fillCircle(centre, badge.width * (0.5f + remoteRing),
                          withAlpha(remoteInk, tile.alpha));
    }
    canvas.fillCircle(centre, badge.width * 0.5f, withAlpha(badgeDisc, tile.alpha));
    const int pixels = std::max(static_cast<int>(std::lround(badge.width * badgeLogo)), 1);
    const auto side = static_cast<float>(pixels);
    const gpu2d::Rect square{std::round(centre.x - side * 0.5f), std::round(centre.y - side * 0.5f),
                             side, side};
    if (tile.runnerPicture != nullptr) {
        canvas.image(tile.runnerPicture->view(), wholeOf(*tile.runnerPicture), square,
                     withAlpha(white, tile.alpha));
        return;
    }
    if (tile.runner) {
        if (const gpu2d::Texture* mark = icons_.mask(*tile.runner, pixels)) {
            canvas.image(mark->view(), wholeOf(*mark), square, withAlpha(white, tile.alpha));
        }
        return;
    }
    const float size = side * runnerLetterSize;
    text_.drawCentred(canvas, tile.runnerLetters,
                      Point{centre.x - text_.measure(tile.runnerLetters, size) * 0.5f, centre.y},
                      size, withAlpha(white, tile.alpha));
}

void TilePainter::paintFrame(Canvas& canvas, const Rect& rect, const Platform& platform,
                             std::string_view console, float alpha) {
    // The border sprite drawn as its own shapes: a stroke and a top-left tab, both on the
    // sprite's diagonal gradient.
    const FrameGeometry frame = frameGeometry(rect);
    const Colour from = unpack(platform.strokeFrom);
    const Colour to = unpack(platform.strokeTo);
    const auto colour = [&rect, from, to, alpha](Point point, float) {
        return withAlpha(mix(from, to, diagonal(rect, point)), alpha);
    };
    const RoundRect outer{rect, frame.outerRadius};
    fillBand(canvas, outer, outer.grown(-frame.stroke), colour);
    // The tab is there for the console's glyph: a store's game, or a console without one, has none.
    const int pixels = std::max(static_cast<int>(std::lround(frame.glyph.width)), 1);
    const gpu2d::Texture* glyph = console.empty() ? nullptr : consoleArt_.glyph(console, pixels);
    if (glyph == nullptr) {
        return;
    }
    fillRoundRect(canvas, RoundRect{Rect{rect.x, rect.y, frame.tab, frame.tab}, frame.tabRadius},
                  colour);
    // Only the tab's inner corner is round: square its other two inner corners.
    const float corner = std::min(frame.tabRadius, frame.tab * 0.5f);
    const auto square = [&canvas, &colour](const Rect& part) {
        fillRoundRect(canvas, RoundRect{part, 0.0f}, colour);
    };
    square(Rect{rect.x + frame.tab - corner, rect.y, corner, corner});
    square(Rect{rect.x, rect.y + frame.tab - corner, corner, corner});
    // iiSU g24.e: the white glyph contain-fitted into a square at the tab's centre.
    const auto side = static_cast<float>(pixels);
    const auto width = static_cast<float>(glyph->width());
    const auto height = static_cast<float>(glyph->height());
    const float fit = side / std::max({width, height, 1.0f});
    canvas.image(
        glyph->view(), wholeOf(*glyph),
        gpu2d::Rect{std::round(frame.glyph.centreX() - side * 0.5f) + (side - width * fit) * 0.5f,
                    std::round(frame.glyph.centreY() - side * 0.5f) + (side - height * fit) * 0.5f,
                    width * fit, height * fit},
        withAlpha(white, alpha));
}

void TilePainter::paintMark(Canvas& canvas, const TileVisual& tile, const Rect& box, Colour ink) {
    // A launcher without a logo (the player's own games) takes the library's glyph.
    if (tile.kind == TileKind::Console) {
        const int pixels =
            std::max(static_cast<int>(std::lround(std::max(box.width, box.height))), 1);
        if (const gpu2d::Texture* mark = consoleArt_.card(tile.console, pixels)) {
            const auto width = std::max(static_cast<float>(mark->width()), 1.0f);
            const auto height = std::max(static_cast<float>(mark->height()), 1.0f);
            const float fit = std::min(box.width / width, box.height / height);
            canvas.image(mark->view(), wholeOf(*mark),
                         gpu2d::Rect{std::round(box.x + (box.width - width * fit) * 0.5f),
                                     std::round(box.y + (box.height - height * fit) * 0.5f),
                                     width * fit, height * fit},
                         withAlpha(ink, tile.alpha));
        }
        return;
    }
    if ((tile.kind == TileKind::Launcher || tile.kind == TileKind::Folder ||
         tile.kind == TileKind::Friends) &&
        tile.logo) {
        const int pixels = std::max(static_cast<int>(std::lround(box.width)), 1);
        if (const gpu2d::Texture* mark = icons_.mask(*tile.logo, pixels)) {
            const auto side = static_cast<float>(pixels);
            canvas.image(mark->view(), wholeOf(*mark),
                         gpu2d::Rect{std::round(box.x), std::round(box.y), side, side},
                         withAlpha(ink, tile.alpha));
        }
        return;
    }
    const auto fill = [&canvas, ink, alpha = tile.alpha](const Rect& rect, float radius) {
        fillRoundRect(canvas, RoundRect{rect, radius}, [ink, alpha](Point, float) {
            return withAlpha(ink, alpha);
        });
    };
    if (tile.kind == TileKind::Giveaways) {
        // A wrapped present: lid and box split by the ribbon, two loops of the bow on top.
        const float ribbon = box.width * 0.12f;
        const float half = (box.width - ribbon) * 0.5f;
        const float lidTop = box.y + box.height * 0.22f;
        const float lid = box.height * 0.2f;
        const float inset = box.width * 0.06f;
        const float bodyTop = lidTop + lid + box.height * 0.04f;
        const float body = box.bottom() - bodyTop;
        const float corner = box.width * 0.05f;
        fill(Rect{box.x, lidTop, half, lid}, corner);
        fill(Rect{box.x + half + ribbon, lidTop, half, lid}, corner);
        fill(Rect{box.x + inset, bodyTop, half - inset, body}, corner);
        fill(Rect{box.x + half + ribbon, bodyTop, half - inset, body}, corner);
        const float loop = box.width * 0.2f;
        fill(Rect{box.centreX() - ribbon * 0.5f - loop, box.y, loop, loop}, loop * 0.5f);
        fill(Rect{box.centreX() + ribbon * 0.5f, box.y, loop, loop}, loop * 0.5f);
        return;
    }
    if (tile.kind == TileKind::Add) {
        // A plus.
        const float bar = box.width * plusBar;
        fill(Rect{box.centreX() - bar * 0.5f, box.y, bar, box.height}, bar * 0.3f);
        fill(Rect{box.x, box.centreY() - bar * 0.5f, box.width, bar}, bar * 0.3f);
        return;
    }
    // Four rounded tiles in a square: a shelf of games.
    const float cell = box.width * glyphTile;
    const float gap = box.width - 2.0f * cell;
    for (int row = 0; row < 2; ++row) {
        for (int column = 0; column < 2; ++column) {
            fill(Rect{box.x + static_cast<float>(column) * (cell + gap),
                      box.y + static_cast<float>(row) * (cell + gap), cell, cell},
                 cell * 0.25f);
        }
    }
}

void TilePainter::paintPhoto(Canvas& canvas, const TileVisual& tile, const RoundRect& card) {
    const Rect& content = card.rect;
    const int pixels =
        std::max(static_cast<int>(std::lround(std::max(content.width, content.height))), 1);
    const gpu2d::Texture* photo = consoleArt_.card(tile.console, pixels);
    if (photo == nullptr) {
        return;
    }
    const auto width = std::max(static_cast<float>(photo->width()), 1.0f);
    const auto height = std::max(static_cast<float>(photo->height()), 1.0f);
    // The console's longer side spans the card; only its glow margin is cut off.
    const float scale = std::min(content.width / width, content.height / height) * photoBleed;
    const Rect placed{content.centreX() - width * scale * 0.5f,
                      content.centreY() - height * scale * 0.5f, width * scale, height * scale};
    const float left = std::max(placed.x, content.x);
    const float top = std::max(placed.y, content.y);
    const float right = std::min(placed.right(), content.right());
    const float bottom = std::min(placed.bottom(), content.bottom());
    if (right <= left || bottom <= top) {
        return;
    }
    const gpu2d::Rect source{(left - placed.x) / scale, (top - placed.y) / scale,
                             (right - left) / scale, (bottom - top) / scale};
    drawTextureRound(canvas, RoundRect{Rect{left, top, right - left, bottom - top}, card.radius},
                     photo->view(), source, withAlpha(white, tile.alpha));
}

void TilePainter::paintCard(Canvas& canvas, const TileVisual& tile, const Rect& content,
                            Colour from, Colour to) {
    const FrameGeometry frame = frameGeometry(content);
    const float alpha = tile.alpha;
    // Under a platform's frame the card keeps the frame's corners.
    const float corners =
        tile.platform != nullptr ? frame.artRadius : tile.corners.value_or(frame.artRadius);
    fillRoundRect(canvas, RoundRect{content, corners},
                  [&content, from, to, alpha](Point point, float) {
                      return withAlpha(mix(from, to, diagonal(content, point)), alpha);
                  });
    const Colour ink =
        theme::luminance(tokenOf(mix(from, to, 0.5f))) > 0.6f ? consoleDarkInk : white;
    paintBlock(canvas, tile, content, ink);
}

void TilePainter::paintBlock(Canvas& canvas, const TileVisual& tile, const Rect& content,
                             Colour ink) {
    const FrameGeometry frame = frameGeometry(content);
    const float alpha = tile.alpha;

    // One name size and one count size for every card, so the face rasterises two sizes; a
    // name or count too wide for one line breaks at spaces.
    const float side = std::min(content.width, content.height);
    const float room = content.width - 2.0f * std::max(frame.tab, frame.stroke * 2.0f);
    const float name = text_.sizeForLineHeight(side * 0.15f);
    const float count = text_.sizeForLineHeight(side * 0.1f);
    const std::vector<std::string_view> lines = settledLines(text_, tile.title, room, name);
    const std::vector<std::string_view> captions = settledLines(text_, tile.caption, room, count);
    const float nameBox = text_.lineHeight(name);
    const float countBox = text_.lineHeight(count);
    // A store still listing shows a spinner on its count's line.
    const bool listing = tile.kind == TileKind::Launcher && tile.loading;
    const float countBlock =
        static_cast<float>(listing ? std::max<std::size_t>(captions.size(), 1) : captions.size()) *
        countBox;
    const float gap = side * 0.04f;
    const bool marked =
        tile.kind == TileKind::Launcher || tile.kind == TileKind::Giveaways ||
        tile.kind == TileKind::Friends || tile.kind == TileKind::Add ||
        tile.kind == TileKind::Folder ||
        (tile.kind == TileKind::Console && consoleArt_.look(tile.console) != CardLook::None);
    if (tile.kind == TileKind::Console && consoleArt_.look(tile.console) == CardLook::Picture) {
        // A photo fills the card; the name and count stand over its foot, outlined.
        paintPhoto(canvas, tile, RoundRect{content, frame.artRadius});
        const float label = static_cast<float>(lines.size()) * nameBox + gap + countBlock;
        float y = content.bottom() - side * photoLabelInset - label + nameBox * 0.5f;
        for (const std::string_view line : lines) {
            text_.drawCentredOutlined(
                canvas, line, Point{content.centreX() - text_.measure(line, name) * 0.5f, y}, name,
                withAlpha(white, alpha), name * photoOutline, withAlpha(photoEdge, alpha));
            y += nameBox;
        }
        float countY = y - nameBox * 0.5f + gap + countBox * 0.5f;
        for (const std::string_view caption : captions) {
            text_.drawCentredOutlined(
                canvas, caption,
                Point{content.centreX() - text_.measure(caption, count) * 0.5f, countY}, count,
                withAlpha(white, alpha), count * photoOutline, withAlpha(photoEdge, alpha));
            countY += countBox;
        }
        return;
    }
    const float markRoom = marked ? side * markGap : 0.0f;
    const float words = markRoom + static_cast<float>(lines.size()) * nameBox + gap + countBlock;
    // The mark gives way to a two-line name, so the block keeps a margin inside the card.
    const float share = tile.kind == TileKind::Console ? consoleMarkSide : markSide;
    const float mark = marked ? std::max(std::min(side * share, content.height * blockMost - words),
                                         side * markSide)
                              : 0.0f;
    const float block = mark + words;
    float y = content.centreY() - block * 0.5f;
    if (marked) {
        paintMark(canvas, tile, Rect{content.centreX() - mark * 0.5f, y, mark, mark}, ink);
    }
    y += mark + markRoom + nameBox * 0.5f;
    for (const std::string_view line : lines) {
        text_.drawCentred(canvas, line,
                          Point{content.centreX() - text_.measure(line, name) * 0.5f, y}, name,
                          withAlpha(ink, alpha));
        y += nameBox;
    }
    float countY = y - nameBox * 0.5f + gap + countBox * 0.5f;
    if (listing) {
        drawLineLoading(canvas, Point{content.centreX(), countY}, countBox,
                        withAlpha(ink, alpha * 0.72f), tile.seconds);
    }
    for (const std::string_view caption : captions) {
        text_.drawCentred(canvas, caption,
                          Point{content.centreX() - text_.measure(caption, count) * 0.5f, countY},
                          count, withAlpha(ink, alpha * 0.72f));
        countY += countBox;
    }
}

void TilePainter::paintIcon(Canvas& canvas, const TileVisual& tile, const Rect& content) {
    const gpu2d::Texture& icon = *tile.icon;
    const auto width = static_cast<float>(icon.width());
    const auto height = static_cast<float>(icon.height());
    const float room = std::min(content.width, content.height) * iconShare;
    const float fit = room / std::max(width, height);
    // A small icon grows by whole pixels, so nearest sampling keeps it crisp.
    const float scale = fit >= 1.0f ? std::floor(fit) : fit;
    const float drawnWidth = width * scale;
    const float drawnHeight = height * scale;
    canvas.image(icon.view(), wholeOf(icon),
                 gpu2d::Rect{std::round(content.centreX() - drawnWidth * 0.5f),
                             std::round(content.centreY() - drawnHeight * 0.5f), drawnWidth,
                             drawnHeight},
                 withAlpha(white, tile.alpha));
}

void TilePainter::paintFallback(Canvas& canvas, const TileVisual& tile, const Rect& content) const {
    if (tile.icon != nullptr) {
        paintIcon(canvas, tile, content);
        return;
    }
    if (tile.loading) {
        paintLoading(canvas, tile, content);
        return;
    }
    if (tiles_.style == theme::TileStyle::Channel || !tile.chrome) {
        paintName(canvas, tile, content);
        return;
    }
    // iiSU yy0.f: the first letter or digit, upper-cased.
    const auto found = std::ranges::find_if(tile.title, [](char c) {
        return std::isalnum(static_cast<std::uint8_t>(c)) != 0;
    });
    if (found == tile.title.end()) {
        return;
    }
    const std::string letter(1, static_cast<char>(std::toupper(static_cast<std::uint8_t>(*found))));
    const float size = text_.sizeForLineHeight(std::clamp(
        std::min(content.width, content.height) * 0.34f, 34.0f * tile.dp, 92.0f * tile.dp));
    const float width = text_.measure(letter, size);
    text_.drawCentred(canvas, letter, Point{content.centreX() - width * 0.5f, content.centreY()},
                      size, withAlpha(fallbackInk, tile.alpha));
}

void TilePainter::paintName(Canvas& canvas, const TileVisual& tile, const Rect& content) const {
    const float side = std::min(content.width, content.height);
    const float size = text_.sizeForLineHeight(side * channelNameLine);
    const float box = text_.lineHeight(size);
    std::vector<std::string_view> lines =
        settledLines(text_, tile.title, content.width - 2.0f * side * channelNameInset, size);
    lines.resize(std::min(lines.size(), channelNameLines));
    const Colour ink =
        tile.chrome ? withAlpha(mix(colourOf(tiles_.edge), black, channelNameDepth), tile.alpha)
                    : withAlpha(bareInk(tile), tile.alpha);
    float y = content.centreY() - box * static_cast<float>(lines.size() - 1) * 0.5f;
    for (const std::string_view line : lines) {
        text_.drawCentred(canvas, line,
                          Point{content.centreX() - text_.measure(line, size) * 0.5f, y}, size,
                          ink);
        y += box;
    }
}

void TilePainter::paintLoading(Canvas& canvas, const TileVisual& tile, const Rect& content) const {
    drawCoverLoading(canvas, content, tile.alpha, tile.seconds);
}

} // namespace opensu::ui
