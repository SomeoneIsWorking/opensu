// interface_theme — one interface theme: a folder holding `theme.json` and the face, sounds and
// music it names (docs/design/interface-themes.md). Every token has a default, the iiSU look's,
// so a theme states only what it changes. A theme is data: `parseTheme` reads it strictly and
// refuses, with why, a file that is too large, has an unknown key, a value out of range or a path
// leading out of its folder.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "config/interface_style.hpp"
#include "settings/sound_set.hpp"
#include "theme_folders.hpp"

namespace opensu::theme {

struct Colour {
    std::uint8_t r{};
    std::uint8_t g{};
    std::uint8_t b{};
    std::uint8_t a{255};

    bool operator==(const Colour&) const = default;
};

/// A colour a theme leaves out: what it would colour stays plain.
inline constexpr Colour none{0, 0, 0, 0};

/// The toolkit's colours (gpu2d `ui::Palette`) and the shell's own.
struct Palette {
    Colour ground{0xF3, 0xF1, 0xFB, 255};
    Colour surface{0xFF, 0xFF, 0xFF, 255};
    Colour control{0xFF, 0xFF, 0xFF, 255};
    Colour controlFocused{0xFF, 0xFF, 0xFF, 255};
    Colour selected{0xC6, 0xB8, 0xF4, 255};
    Colour ink{0x2B, 0x25, 0x40, 255};
    Colour inkMuted{0x5C, 0x55, 0x74, 255};
    Colour inkFaint{0x5C, 0x55, 0x74, 255};
    /// Switches, sliders and progress, running to `accentEnd` from left to right.
    Colour accent{0x27, 0xC4, 0xF5, 255};
    Colour accentEnd{0x7C, 0x5C, 0xF6, 255};
    Colour onAccent{0xFF, 0xFF, 0xFF, 255};
    Colour track{0xCF, 0xC9, 0xDE, 255};
    Colour focusRing{0x7C, 0x5C, 0xF6, 255};
    /// A focused row's fill, the accents deep enough for `onFocus` to read on.
    Colour focusFill{0x05, 0x7D, 0xB4, 255};
    Colour focusFillEnd{0x78, 0x57, 0xF2, 255};
    Colour onFocus{0xFF, 0xFF, 0xFF, 255};
    /// The accent as words: values, ticks, the Add tile.
    Colour accentInk{0x6D, 0x4B, 0xE8, 255};
    /// Between rows of a card, and under it.
    Colour divider{0x2B, 0x25, 0x40, 0x12};
    Colour cardShadow{0x1A, 0x10, 0x30, 0x20};
    Colour scrim{0x2B, 0x25, 0x40, 120};
    Colour toast{0x2B, 0x25, 0x40, 240};
    Colour toastError{0xB3, 0x26, 0x1E, 240};
    Colour onToast{0xFF, 0xFF, 0xFF, 255};
    Colour onToastError{0xFF, 0xFF, 0xFF, 255};
    Colour danger{0xB3, 0x26, 0x1E, 255};
    /// Home's ground, washed from the top colour to the bottom one.
    Colour groundTop{0xF3, 0xF1, 0xFB, 255};
    Colour groundBottom{0xF3, 0xF1, 0xFB, 255};
    /// Over every ground, from its top left and bottom right corners.
    Colour washStart{0xD9, 0xCC, 0xFF, 255};
    Colour washEnd{0xBF, 0xEE, 0xFF, 255};
    /// iiSU's dot grid over Home's ground.
    bool groundDots{true};
    /// The top bar's title, the corner prompts and their glyphs.
    Colour chromeInk{0x2B, 0x25, 0x40, 255};

    bool operator==(const Palette&) const = default;
};

/// A colour of a palette and what `theme.json` calls it.
struct PaletteColour {
    std::string_view key;
    Colour Palette::* colour;
};

/// Every colour of a palette, under its key in `theme.json`.
inline constexpr std::array paletteColours{
    PaletteColour{"ground", &Palette::ground},
    PaletteColour{"surface", &Palette::surface},
    PaletteColour{"control", &Palette::control},
    PaletteColour{"controlFocused", &Palette::controlFocused},
    PaletteColour{"selected", &Palette::selected},
    PaletteColour{"ink", &Palette::ink},
    PaletteColour{"inkMuted", &Palette::inkMuted},
    PaletteColour{"inkFaint", &Palette::inkFaint},
    PaletteColour{"accent", &Palette::accent},
    PaletteColour{"accentEnd", &Palette::accentEnd},
    PaletteColour{"onAccent", &Palette::onAccent},
    PaletteColour{"track", &Palette::track},
    PaletteColour{"focusRing", &Palette::focusRing},
    PaletteColour{"focusFill", &Palette::focusFill},
    PaletteColour{"focusFillEnd", &Palette::focusFillEnd},
    PaletteColour{"onFocus", &Palette::onFocus},
    PaletteColour{"accentInk", &Palette::accentInk},
    PaletteColour{"divider", &Palette::divider},
    PaletteColour{"cardShadow", &Palette::cardShadow},
    PaletteColour{"scrim", &Palette::scrim},
    PaletteColour{"toast", &Palette::toast},
    PaletteColour{"toastError", &Palette::toastError},
    PaletteColour{"onToast", &Palette::onToast},
    PaletteColour{"onToastError", &Palette::onToastError},
    PaletteColour{"danger", &Palette::danger},
    PaletteColour{"groundTop", &Palette::groundTop},
    PaletteColour{"groundBottom", &Palette::groundBottom},
    PaletteColour{"washStart", &Palette::washStart},
    PaletteColour{"washEnd", &Palette::washEnd},
    PaletteColour{"chromeInk", &Palette::chromeInk},
};

/// Ems in dp, and the face they are set in.
struct Type {
    /// A TTF or OTF in the theme's folder; empty for the shell's own face (Cal Sans).
    std::filesystem::path face;
    float title{22.0f};
    float heading{11.5f};
    float body{15.5f};
    float caption{11.5f};
    float value{14.0f};
    float hint{13.0f};
    float toast{14.0f};

    bool operator==(const Type&) const = default;
};

/// Lengths in dp.
struct Shape {
    float radius{12.0f};
    float smallRadius{9.0f};
    float outline{1.8f};
    float focusRing{2.2f};
    float focusGap{2.0f};

    bool operator==(const Shape&) const = default;
};

/// Lengths in dp.
struct Spacing {
    float gap{5.0f};
    float pad{14.0f};
    float section{16.0f};
    float rowHeight{50.0f};
    float compactRowHeight{40.0f};
    float sidebarWidth{210.0f};
    float contentWidth{600.0f};
    float hintBarHeight{34.0f};
    float dialogWidth{380.0f};

    bool operator==(const Spacing&) const = default;
};

enum class TileStyle : std::uint8_t {
    /// iiSU's glass chrome with its turning cyan-to-violet selection ring.
    Glass,
    /// A white glossy body with a thin edge, an empty slot a faint well, focus an accent outline.
    Channel,
    /// A flat card with the picture on it and the name under that, focus the whole card's colour.
    Label,
};

struct Tiles {
    TileStyle style{TileStyle::Glass};
    /// How large the focused tile grows, over its rest size: 1 keeps iiSU's focus pulse alone.
    float grow{1.0f};
    /// A channel tile's body, its edge, an empty slot's well and the focused tile's outline.
    Colour body{0xFF, 0xFF, 0xFF, 255};
    Colour edge{0xC9, 0xCD, 0xD3, 255};
    Colour well{0xE4, 0xE7, 0xEB, 255};
    Colour focus{0x3C, 0xB4, 0xE5, 255};
    /// A tile's width over its height on a page of set columns.
    float aspect{1.0f};

    bool operator==(const Tiles&) const = default;
};

struct Home {
    /// The interface style the theme starts in, until the player picks one.
    config::InterfaceStyle style{config::InterfaceStyle::Tiles};
    /// The interface styles the theme works in, `style` among them, in the order they are offered.
    std::vector<config::InterfaceStyle> styles{config::allInterfaceStyles.begin(),
                                               config::allInterfaceStyles.end()};
    /// Whether a light theme's Showcase is light: dark words on art that fades into its ground. A
    /// dark theme's is dark either way.
    bool lightArt{false};
    /// The scroll mode the theme gives Home until the player picks one: pages, else scrolling.
    bool pages{false};
    /// A band along the bottom edge with the time large and the date under it.
    bool clockBar{false};
    /// Whether the top bar's status pill shows the time.
    bool pillClock{true};
    /// A page's tiles across in pages mode; 0 is iiSU's page, as many square tiles as fit, filled
    /// by columns. Set, the page is `columns` by `rows`, centred, and slides when it turns.
    int columns{0};
    int rows{3};
    /// Whether a page of set columns fills row by row, else column by column.
    bool fillRows{false};

    bool operator==(const Home&) const = default;
};

/// What the Showcase style draws.
struct Showcase {
    /// The focused game's art and logo over the rows; without them the covers are large.
    bool art{true};
    /// Square covers, else upright ones.
    bool square{false};
    /// Each cover's name under it.
    bool names{false};
    /// The focused cover's outline in `focusRing` with a gap, else in the words' colour.
    bool accentRing{false};

    bool operator==(const Showcase&) const = default;
};

/// The interface sounds the theme brings: one of openSU's shipped sets, or a folder of the
/// theme holding the effects' files (`audio::shippedFile`'s names).
struct Sounds {
    settings::SoundSet set{settings::SoundSet::Marimba};
    /// In the theme's folder; empty for `set`. An effect without a file there plays `set`'s.
    std::filesystem::path folder;

    bool operator==(const Sounds&) const = default;
};

enum class GameColourUse : std::uint8_t {
    None,
    /// The accents, and a trace of them on the ground (`inGameColours`).
    Accents,
    /// Every colour (`inGameHue`).
    Full,
};

/// The two grounds a theme may be drawn on; one without them has a single look.
enum class Side : std::uint8_t { Light, Dark };

struct InterfaceTheme {
    /// How the setting names it (the folder's name, or `user/<folder>`).
    std::string id;
    std::string name;
    std::string author;
    /// One line for the settings row: whose it is and its licence.
    std::string note;
    /// Its licence's SPDX name, and its version as its author counts; both only shown.
    std::string licence;
    std::string version;
    std::filesystem::path folder;
    /// Which of its sides this is; nothing for a theme with a single look.
    std::optional<Side> side;
    /// When its manifest was written, so one replaced in its place is another theme.
    std::filesystem::file_time_type written{};
    Palette palette;
    /// What of the palette takes the focused game's colours when the player has that on; a theme
    /// with an accent of its own keeps it unless it says so.
    GameColourUse gameColours{GameColourUse::Accents};
    Type type;
    Shape shape;
    Spacing spacing;
    Tiles tiles;
    Home home;
    Showcase showcase;
    Sounds sounds;
    /// A loop played behind the menus, in the theme's folder; empty for none.
    std::filesystem::path music;
    /// Its `theme.lua` (`ThemeScript`); empty without one.
    std::filesystem::path script;

    bool operator==(const InterfaceTheme&) const = default;
};

/// The colour `text` writes, #RRGGBB or #RRGGBBAA.
[[nodiscard]] std::optional<Colour> colourFrom(std::string_view text) noexcept;

/// What a theme's script is called in its folder.
inline constexpr const char* scriptFile = "theme.lua";

/// The most a manifest may hold.
inline constexpr std::size_t manifestLimit = std::size_t{64} << 10U;
/// The most a theme's face, a sound and its music may each hold.
inline constexpr std::uintmax_t faceLimit = std::uintmax_t{16} << 20U;
inline constexpr std::uintmax_t soundLimit = std::uintmax_t{4} << 20U;
inline constexpr std::uintmax_t musicLimit = std::uintmax_t{16} << 20U;

/// The theme `manifest` describes, its files in `folder`, under `id`, on its side `side` where it
/// has two; nothing, with `error` saying why, when any of it breaks the format.
[[nodiscard]] std::optional<InterfaceTheme> parseTheme(std::string_view manifest,
                                                       const std::filesystem::path& folder,
                                                       std::string id, Side side,
                                                       std::string& error);

/// The theme in `folder`: its manifest read (at most `manifestLimit`) and parsed.
[[nodiscard]] std::optional<InterfaceTheme>
readTheme(const std::filesystem::path& folder, std::string id, Side side, std::string& error);

/// The theme's file for the effect file `name` (`audio::shippedFile`) in its sounds folder;
/// nothing when it has none, or, with `error` saying why, when the file there leads out of the
/// folder, is not a file or is larger than `soundLimit`.
[[nodiscard]] std::optional<std::filesystem::path>
soundFile(const InterfaceTheme& theme, std::string_view name, std::string& error);

} // namespace opensu::theme
