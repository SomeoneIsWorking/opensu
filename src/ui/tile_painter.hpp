// tile_painter — draws one home grid tile the way iiSU's grid renderer does.
//
// Draw order is iiSU nx2.j: shadow, outer focus ring, glass chrome, art, inner
// focus ring, all scaled about the tile centre. A game tile has no title and no
// badges: iiSU's grid path draws neither (home-grid.md §3.6, §3.8). A console tile is drawn from
// the chosen console art theme (`ConsoleArt`): its card as the whole tile for a tile theme
// (iiSU's); a picture theme's photo filling the platform's colours, with the console's name and
// game count outlined over its foot; otherwise the theme's drawing above the name and count, or no
// picture when the theme has none for it; the platform frame carries
// the theme's glyph in its tab. A launcher and the combined library are cards in the same shape,
// with the store's logo or a library glyph above the name; the Add tile is a dashed outline in the
// theme's accent, with nothing filled.
// A store game that is owned in more than one store carries a row of store icons in its
// bottom-right corner, and one its store has an update for a down arrow on the same disc in its
// top-right corner (openSU's own). An interface theme's `channel` style draws the tile
// instead as a white glossy body with a thin edge, an empty slot as a faint well and focus as an
// accent outline; art far from the cell's shape stands whole on the body instead of being cropped.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "paint.hpp"

#include "console_art.hpp"
#include "gpu2d/ui/typesetter.hpp"
#include "home_layout.hpp"
#include "interface_theme.hpp"
#include "platform.hpp"
#include "round_shape.hpp"
#include "theme/interface_theme.hpp"
#include "tile_geometry.hpp"
#include "vector_icon.hpp"

namespace opensu::ui {

/// What a tile stands for.
enum class TileKind : std::uint8_t {
    Game,
    /// A console standing for its ROMs.
    Console,
    /// A store standing for its library.
    Launcher,
    /// The stores' free-to-keep offers.
    Giveaways,
    Friends,
    /// Adds to the library: a game of the player's own, a ROM folder, an integration.
    Add,
    /// One of the player's folders, drawn with its icon.
    Folder,
};

/// Everything one tile is drawn from.
struct TileVisual {
    /// The tile's cell on the canvas, before scaling.
    Rect rect;
    /// The short side of one grid cell.
    float cell{};
    /// Pixels per dp.
    float dp{1.0f};
    /// Focus scale, press pulse and entrance scale combined.
    float scale{1.0f};
    float alpha{1.0f};
    bool focused{false};
    /// Whether the focused tile carries iiSU's cyan to violet selection ring: the grid's does, the
    /// list's does not.
    bool selectionRing{true};
    /// Whether the style's body, edge and shadow stand round the content.
    bool chrome{true};
    /// The content's corners in pixels; unset, the style's.
    std::optional<float> corners;
    /// An empty slot: chrome only.
    bool placeholder{false};
    /// Dark or light chrome (iiSU ya0.e).
    bool dark{false};
    float ringDegrees{0.0f};
    /// Cover art, or null for none.
    const gpu2d::Texture* art{nullptr};
    /// The game's own icon, drawn small in the middle of a tile with no art; null for none.
    const gpu2d::Texture* icon{nullptr};
    /// The platform frame, or null for an unframed tile.
    const Platform* platform{nullptr};
    /// The ES-DE system whose drawing a console tile carries and whose glyph a framed tile's tab
    /// carries; empty for none.
    std::string_view console;
    std::string_view title;
    TileKind kind{TileKind::Game};
    /// A folder's second line, its game count.
    std::string_view caption;
    /// A launcher's logo.
    std::optional<Icon> logo;
    /// What runs the game (`runnerMark`), as a badge in its corner: `runnerPicture` when it has
    /// loaded, else the shipped mark, else `runnerLetters`; none when all three are empty.
    std::optional<Icon> runner;
    const gpu2d::Texture* runnerPicture{nullptr};
    std::string_view runnerLetters;
    /// The runner is another openSU's, which a ring round the badge says.
    bool runnerRemote{false};
    /// The game is not installed: its art is greyed.
    bool greyed{false};
    /// The game's store has an update for it.
    bool update{false};
    /// The game runs on the paired openSU it is listed from (`library::runsOnItsHost`).
    bool playing{false};
    /// The game suspended itself here; not drawn while it plays on its host.
    bool suspended{false};
    /// How far its install or update is, in percent: its art is dimmed under a ring that fills.
    std::optional<int> installing{};
    /// Whether the cover is on its way (downloading, queued or decoding): a spinner stands in for
    /// the no-art letter.
    bool loading{false};
    /// The clock the spinner turns by.
    double seconds{0.0};

    /// Every field above folded into one number: two visuals that draw alike have the same one.
    /// The `channel` style's focus outline in a game's colours; unset, the theme's.
    std::optional<Colour> outline;
    [[nodiscard]] std::uint64_t fingerprint() const noexcept;
};

struct ChromeVariant;

class TilePainter {
  public:
    TilePainter(IconAtlas& icons, ConsoleArt& consoleArt, gpu2d::ui::Typesetter& text) noexcept
        : icons_{icons}, consoleArt_{consoleArt}, text_{text} {
    }

    /// The interface theme's tile style and colours, and its accent for the Add tile.
    void setTheme(const theme::InterfaceTheme& tokens) noexcept {
        tiles_ = tokens.tiles;
        accentInk_ = colourOf(tokens.palette.accentInk);
        labelInk_ = colourOf(tokens.palette.ink);
        labelFocusInk_ = colourOf(tokens.palette.onFocus);
    }

    void paint(Canvas& canvas, const TileVisual& tile);
    /// A focused tile's selection ring, under its body or over it; nothing for a tile without one.
    void paintRing(Canvas& canvas, const TileVisual& tile, bool over) const;
    /// The tile without its selection ring.
    void paintBody(Canvas& canvas, const TileVisual& tile);

  private:
    /// The `channel` style's body, well, edge and focus outline around the same content.
    void paintChannel(Canvas& canvas, const TileVisual& tile, const TileGeometry& geometry);
    /// The `label` style's card: the content over the tile's name.
    void paintLabel(Canvas& canvas, const TileVisual& tile, TileGeometry geometry);
    void paintShadow(Canvas& canvas, const TileGeometry& geometry, const ChromeVariant& variant,
                     float alpha) const;
    /// The `channel` style's focus: an accent outline just outside `body`, a soft glow round it.
    void paintOutline(Canvas& canvas, const RoundRect& body, float stroke, Colour focus) const;
    /// The colour of `tile`'s focus outline.
    [[nodiscard]] Colour outlineOf(const TileVisual& tile) const;
    struct Ring {
        float inset;
        float degrees;
        float alpha;
    };
    void paintRing(Canvas& canvas, const TileGeometry& geometry, const Ring& ring) const;
    void paintChrome(Canvas& canvas, const TileGeometry& geometry, const ChromeVariant& variant,
                     bool focused, float alpha) const;
    void paintContent(Canvas& canvas, const TileVisual& tile, const TileGeometry& geometry);
    void paintFrame(Canvas& canvas, const Rect& rect, const Platform& platform,
                    std::string_view console, float alpha);
    void paintFallback(Canvas& canvas, const TileVisual& tile, const Rect& content) const;
    /// A tile with no art in the `channel` style or without chrome: the game's name, broken at
    /// spaces.
    void paintName(Canvas& canvas, const TileVisual& tile, const Rect& content) const;
    void paintLoading(Canvas& canvas, const TileVisual& tile, const Rect& content) const;
    /// The icon centred at a whole multiple of its size, or shrunk to fit: never stretched.
    static void paintIcon(Canvas& canvas, const TileVisual& tile, const Rect& content);
    /// A folder's card: a gradient with the mark, the name and the count centred on it.
    void paintCard(Canvas& canvas, const TileVisual& tile, const Rect& content, Colour from,
                   Colour to);
    /// The Add tile: a dashed outline in the accent with a plus and its words, nothing filled.
    void paintAdd(Canvas& canvas, const TileVisual& tile, const TileGeometry& geometry);
    /// A card's mark, name and count centred on it.
    void paintBlock(Canvas& canvas, const TileVisual& tile, const Rect& content, Colour ink);
    void paintMark(Canvas& canvas, const TileVisual& tile, const Rect& box, Colour ink);
    /// A console's photo over `card`, its longer side spanning the card.
    void paintPhoto(Canvas& canvas, const TileVisual& tile, const RoundRect& card);
    void paintRunner(Canvas& canvas, const TileVisual& tile, const Rect& content);
    void paintInstalling(Canvas& canvas, const TileVisual& tile, const RoundRect& content) const;
    void paintUpdate(Canvas& canvas, const TileVisual& tile, const Rect& content) const;
    void paintPlaying(Canvas& canvas, const TileVisual& tile, const Rect& content) const;
    void paintSuspended(Canvas& canvas, const TileVisual& tile, const Rect& content);

    IconAtlas& icons_;
    ConsoleArt& consoleArt_;
    gpu2d::ui::Typesetter& text_;
    theme::Tiles tiles_;
    Colour accentInk_{white};
    Colour labelInk_{};
    Colour labelFocusInk_{white};
};

/// A cover crop of a `width` x `height` image for a `target` (iiSU e01.k, centred anchors).
[[nodiscard]] gpu2d::Rect coverSource(float width, float height, const Rect& target) noexcept;

} // namespace opensu::ui
