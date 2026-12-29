// Interface themes: the shipped folders open in the format, a theme states only what it changes,
// a manifest that breaks the format is refused with why, and a sound file is taken only from inside
// the theme's sounds folder.
#include "support/test_main.hpp"
#include "theme/contrast.hpp"
#include "theme/interface_theme.hpp"
#include "theme/interface_themes.hpp"
#include "theme/theme_check.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;
using opensu::theme::Colour;
using opensu::theme::contrast;
using opensu::theme::GameColourUse;
using opensu::theme::InterfaceTheme;
using opensu::theme::InterfaceThemes;
using opensu::theme::luminance;
using opensu::theme::Palette;
using opensu::theme::parseTheme;
using opensu::theme::Side;
using opensu::theme::textContrast;

void expect(bool condition, const std::string& what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what.c_str());
        std::exit(1);
    }
}

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}

/// The refusal `manifest` meets in `folder`, empty when it parses.
std::string refusal(const std::string& manifest, const fs::path& folder) {
    std::string error;
    const std::optional<InterfaceTheme> theme =
        parseTheme(manifest, folder, "t", Side::Light, error);
    return theme ? std::string{} : error;
}

void shippedThemesOpen() {
    const InterfaceThemes themes{fs::path{OPENSU_ASSETS_DIR} / "interface-themes",
                                 fs::path{OPENSU_TEST_SCRATCH} / "no-user-themes"};
    const std::vector<std::shared_ptr<const InterfaceTheme>> listed = themes.list(Side::Light);
    expect(!listed.empty() && listed.front()->id == "backlit",
           "the default, Backlit, is shipped and listed first");
    std::string error;
    const std::shared_ptr<const InterfaceTheme> fallback = themes.open({}, Side::Dark, error);
    expect(fallback != nullptr && fallback->id == "backlit" &&
               fallback->home.style == opensu::config::InterfaceStyle::Showcase,
           "no choice opens Backlit, in Showcase: " + error);
    const std::shared_ptr<const InterfaceTheme> glass = themes.open("glass", Side::Light, error);
    expect(glass != nullptr, "Glass opens: " + error);
    InterfaceTheme defaults;
    defaults.id = glass->id;
    defaults.name = glass->name;
    defaults.author = glass->author;
    defaults.note = glass->note;
    defaults.folder = glass->folder;
    defaults.side = Side::Light;
    defaults.written = glass->written;
    expect(*glass == defaults, "Glass is the tokens' defaults");
    for (const std::shared_ptr<const InterfaceTheme>& theme : listed) {
        expect(themes.open(theme->id, Side::Light, error) != nullptr,
               theme->id + " opens: " + error);
    }
}

void luminanceIsLinear() {
    expect(luminance(Colour{0, 0, 0, 255}) == 0.0f, "black has no luminance");
    expect(std::fabs(luminance(Colour{255, 255, 255, 255}) - 1.0f) < 1e-5f, "white has it all");
    expect(std::fabs(luminance(Colour{128, 128, 128, 255}) - 0.2158605f) < 1e-5f,
           "mid grey is linearised");
    // iiSU's backgrounds: tz5.q rgb(20,18,24) and tz5.x rgb(254,247,255).
    expect(luminance(Colour{20, 18, 24, 255}) < 0.5f &&
               luminance(Colour{254, 247, 255, 255}) >= 0.5f,
           "a dark background is dark and a light one light");
}

void shippedThemesReadWell() {
    const InterfaceThemes themes{fs::path{OPENSU_ASSETS_DIR} / "interface-themes",
                                 fs::path{OPENSU_TEST_SCRATCH} / "no-user-themes"};
    for (const std::shared_ptr<const InterfaceTheme>& theme : themes.list(Side::Light)) {
        for (const std::string& problem : opensu::theme::problemsOf(theme->folder)) {
            expect(false, theme->id + ": " + problem);
        }
    }
}

void aThemeThatDoesNotReadIsFound(const fs::path& root) {
    write(root / "pale" / "theme.json",
          R"({"format": 1, "name": "Pale", "licence": "MIT", "version": "1.2",
              "palette": {"ground": "#FFFFFF", "ink": "#DDDDDD", "accent": "#202020"}})");
    const std::vector<std::string> problems = opensu::theme::problemsOf(root / "pale");
    expect(std::ranges::any_of(problems,
                               [](const std::string& problem) {
                                   return problem.starts_with("ink on ground has contrast");
                               }),
           "pale words on white are found");
    std::string error;
    const std::optional<InterfaceTheme> pale =
        opensu::theme::openWhole(root / "pale", "pale", Side::Light, error);
    expect(pale && pale->licence == "MIT" && pale->version == "1.2",
           "a theme states its licence and version: " + error);
    write(root / "pale" / "theme.lua", "return 3");
    expect(opensu::theme::problemsOf(root / "pale").size() == 1 &&
               !opensu::theme::openWhole(root / "pale", "pale", Side::Light, error),
           "one whose script does not open is not whole");
}

/// A theme written before the gradient, the ink and the wash were tokens.
void anOlderThemeKeepsItsLook() {
    std::string error;
    const std::optional<InterfaceTheme> theme =
        parseTheme(R"({"format": 1, "name": "Old", "palette": {"ground": "#102010",
                       "surface": "#203020", "ink": "#E0F0E0", "accent": "#F0C020",
                       "onAccent": "#101010"}})",
                   {}, "old", Side::Light, error);
    expect(theme.has_value(), "it opens: " + error);
    if (!theme) {
        return;
    }
    const Palette& palette = theme->palette;
    expect(palette.accentEnd == opensu::theme::none && palette.focusFillEnd == opensu::theme::none,
           "its accent stays one colour");
    expect(palette.focusFill == palette.accent && palette.onFocus == palette.onAccent &&
               palette.focusRing == palette.accent,
           "the focus is its accent, under the words it named for it");
    expect(contrast(palette.accentInk, palette.surface) >= textContrast,
           "values are tinted with it, readable");
    expect(palette.washStart == opensu::theme::none && palette.washEnd == opensu::theme::none,
           "its ground has no wash of another colour");
    expect(palette.divider.r == palette.ink.r && palette.divider.a < 64, "dividers are its ink's");
    expect(theme->gameColours == GameColourUse::None, "and it keeps its colours over a game");
    const std::optional<InterfaceTheme> open = parseTheme(
        R"({"format": 1, "name": "Open", "palette": {"accent": "#F0C020"}, "gameColours": true})",
        {}, "open", Side::Light, error);
    expect(open && open->gameColours == GameColourUse::Accents, "unless it says otherwise");
    const std::optional<InterfaceTheme> full = parseTheme(
        R"({"format": 1, "name": "Full", "gameColours": "full"})", {}, "full", Side::Light, error);
    expect(full && full->gameColours == GameColourUse::Full, "every colour, when it says full");
}

void aThemeStatesWhatItChanges(const fs::path& root) {
    const fs::path folder = root / "small";
    write(folder / "face.ttf", "not checked here");
    write(folder / "loop.ogg", "not checked here");
    fs::create_directories(folder / "sounds");
    std::string error;
    const std::optional<InterfaceTheme> theme =
        parseTheme(R"({"format": 1, "name": "Small", "palette": {"accent": "#3CB4E580"},
                       "type": {"face": "face.ttf", "body": 16}, "tiles": {"style": "channel"},
                       "home": {"style": "wall", "lightArt": true, "scroll": "pages", "clockBar": true, "columns": 5, "fill": "rows"},
                       "showcase": {"art": false, "covers": "square", "names": true, "ring": "accent"},
                       "sounds": {"set": "glass", "folder": "sounds"}, "music": "loop.ogg"})",
                   folder, "small", Side::Light, error);
    expect(theme.has_value(), "a small theme parses: " + error);
    if (!theme) {
        return;
    }
    const InterfaceTheme& small = *theme;
    const InterfaceTheme defaults;
    expect(small.home.style == opensu::config::InterfaceStyle::Wall && small.home.lightArt &&
               defaults.home.style == opensu::config::InterfaceStyle::Tiles,
           "a theme names the style it starts in, tiles unset");
    expect(small.palette.accent == opensu::theme::Colour{0x3C, 0xB4, 0xE5, 0x80} &&
               small.palette.ink == defaults.palette.ink,
           "a colour set is taken, the rest keep their defaults");
    expect(small.type.face == fs::weakly_canonical(folder / "face.ttf") &&
               small.type.body == 16.0f && small.type.title == defaults.type.title,
           "the face is the folder's file and one size changes");
    expect(small.tiles.style == opensu::theme::TileStyle::Channel && small.home.pages &&
               small.home.clockBar && small.home.pillClock,
           "the tiles and Home take the options set");
    expect(small.home.columns == 5 && small.home.rows == 3 && small.home.fillRows &&
               small.tiles.aspect == 1.0f && defaults.home.columns == 0 && !defaults.home.fillRows,
           "a page's columns and fill are set, its rows and the tiles' shape keep their defaults");
    expect(!small.showcase.art && small.showcase.square && small.showcase.names &&
               small.showcase.accentRing && defaults.showcase.art && !defaults.showcase.square,
           "Showcase takes its options");
    expect(small.sounds.set == opensu::settings::SoundSet::Glass &&
               small.sounds.folder == fs::weakly_canonical(folder / "sounds") &&
               small.music == fs::weakly_canonical(folder / "loop.ogg"),
           "the sounds and the music are the folder's");
}

void brokenManifestsAreRefused(const fs::path& root) {
    const fs::path folder = root / "broken";
    write(folder / "face.ttf", "x");
    write(folder / "face.png", "x");
    write(root / "outside.ttf", "x");
    fs::create_directories(folder);
    std::error_code ec;
    fs::create_symlink(root / "outside.ttf", folder / "link.ttf", ec);
    const std::vector<std::pair<std::string, std::string>> cases{
        {"[]", "is not a JSON object"},
        {"{", "is not a JSON object"},
        {R"({"name": "X"})", "format is not 1"},
        {R"({"format": 2, "name": "X"})", "format is not 1"},
        {R"({"format": 1})", "name is missing"},
        {R"({"format": 1, "name": "X", "script": "run.sh"})", "script is not a key"},
        {R"({"format": 1, "name": "X", "palette": {"glow": "#FFFFFF"}})", "palette.glow is not"},
        {R"({"format": 1, "name": "X", "palette": {"ink": "red"}})", "palette.ink is not a colour"},
        {R"({"format": 1, "name": "X", "palette": {"ink": "#GG0000"}})", "is not a colour"},
        {R"({"format": 1, "name": "X", "palette": []})", "palette is not an object"},
        {R"({"format": 1, "name": "X", "type": {"body": 900}})", "type.body is outside"},
        {R"({"format": 1, "name": "X", "type": {"body": "big"}})", "type.body is not a number"},
        {R"({"format": 1, "name": "X", "tiles": {"grow": 3}})", "tiles.grow is outside"},
        {R"({"format": 1, "name": "X", "tiles": {"style": "neon"}})",
         "not glass, channel or label"},
        {R"({"format": 1, "name": "X", "home": {"scroll": "both"}})", "not pages or scrolling"},
        {R"({"format": 1, "name": "X", "showcase": {"covers": "round"}})", "not square or upright"},
        {R"({"format": 1, "name": "X", "home": {"clockBar": 1}})", "is not true or false"},
        {R"({"format": 1, "name": "X", "home": {"columns": 0}})", "home.columns is outside"},
        {R"({"format": 1, "name": "X", "home": {"rows": 2.5}})", "is not a whole number"},
        {R"({"format": 1, "name": "X", "home": {"fill": "spiral"}})", "not rows or columns"},
        {R"({"format": 1, "name": "X", "tiles": {"aspect": 3}})", "tiles.aspect is outside"},
        {R"({"format": 1, "name": "X", "home": {"style": "iisu"}})", "home.style is not"},
        {R"({"format": 1, "name": "X", "gameColours": "all"})", "gameColours is not"},
        {R"({"format": 1, "name": "X", "sounds": {"set": "iisu"}})", "not marimba, glass or"},
        {R"({"format": 1, "name": "X", "type": {"face": "../outside.ttf"}})", "not a path inside"},
        {R"({"format": 1, "name": "X", "type": {"face": "/etc/passwd"}})", "not a path inside"},
        {R"({"format": 1, "name": "X", "type": {"face": "a\\b.ttf"}})", "not a path inside"},
        {R"({"format": 1, "name": "X", "type": {"face": "face.png"}})", "is not a .ttf or .otf"},
        {R"({"format": 1, "name": "X", "type": {"face": "gone.ttf"}})", "names no file"},
        {R"({"format": 1, "name": "X", "sounds": {"folder": "none"}})", "names no folder"},
        {R"({"format": 1, "name": "X", "music": "face.ttf"})", "is not a .ogg or .wav"},
        {R"({"format": 1, "name": "X\u0001"})", "holds a control character"},
        {R"({"format": 1, "name": ")" + std::string(60, 'n') + R"("})", "longer than 48"},
        {std::string(opensu::theme::manifestLimit + 1, ' '), "larger than 64 KiB"},
    };
    for (const auto& [manifest, why] : cases) {
        const std::string error = refusal(manifest, folder);
        std::string what = manifest.substr(0, 80);
        what += " is refused for \"" + why + "\", not \"";
        what += error + "\"";
        expect(error.find(why) != std::string::npos, what);
    }
    if (!ec) {
        expect(refusal(R"({"format": 1, "name": "X", "type": {"face": "link.ttf"}})", folder)
                       .find("leads out of the theme's folder") != std::string::npos,
               "a link out of the folder is refused");
    }
}

/// A theme with two sides: the shared part once, each side's colours over it.
void aThemeHasTwoSides() {
    constexpr const char* manifest =
        R"({"format": 1, "name": "Both", "palette": {"accent": "#3CB4E5"},
            "home": {"style": "wall"}, "tiles": {"grow": 1.1},
            "light": {"palette": {"ground": "#F0F0F0"}, "home": {"lightArt": true}},
            "dark": {"palette": {"ground": "#101010"}, "tiles": {"body": "#202020"}}})";
    std::string error;
    const std::optional<InterfaceTheme> light = parseTheme(manifest, {}, "t", Side::Light, error);
    const std::optional<InterfaceTheme> dark = parseTheme(manifest, {}, "t", Side::Dark, error);
    expect(light && dark, "both sides open: " + error);
    if (!light || !dark) {
        return;
    }
    expect(light->side == Side::Light && dark->side == Side::Dark, "each says which it is");
    expect(light->palette.ground == Colour{0xF0, 0xF0, 0xF0, 255} &&
               dark->palette.ground == Colour{0x10, 0x10, 0x10, 255} &&
               light->palette.accent == dark->palette.accent,
           "a side's colours are its own, the shared ones both's");
    expect(light->home.lightArt && !dark->home.lightArt && light->home.style == dark->home.style &&
               dark->tiles.body == Colour{0x20, 0x20, 0x20, 255} &&
               light->tiles.grow == dark->tiles.grow,
           "a side adds to the shared parts");
    const std::optional<InterfaceTheme> single =
        parseTheme(R"({"format": 1, "name": "One"})", {}, "t", Side::Dark, error);
    expect(single && !single->side, "a theme without sides has a single look");
    const std::optional<InterfaceTheme> styled = parseTheme(
        R"({"format": 1, "name": "One", "home": {"style": "wall", "styles": ["split", "wall"]}})",
        {}, "t", Side::Dark, error);
    using enum opensu::config::InterfaceStyle;
    expect(styled && styled->home.styles == std::vector{Wall, Split} && single &&
               single->home.styles == std::vector{Tiles, Showcase, Wall, Split},
           "a theme works in the styles it lists, else in all: " + error);
    const std::vector<std::pair<std::string, std::string>> cases{
        {R"("home": {"styles": "wall"})", "home.styles is not a list"},
        {R"("home": {"styles": ["tiles", "cinema"]})", "home.styles has \"cinema\""},
        {R"("home": {"styles": [3]})", "home.styles has 3"},
        {R"("home": {"styles": []})", "home.styles does not have tiles"},
        {R"("home": {"style": "showcase", "styles": ["wall"]})", "does not have showcase"},
        {R"("light": {})", "go together"},
        {R"("light": {}, "dark": 1)", "dark is not an object"},
        {R"("light": {}, "dark": {"type": {}})", "dark.type is not a key"},
        {R"("light": {}, "dark": {"home": {"rows": 2}})", "dark.home.rows is not a key"},
        {R"("light": {}, "dark": {"tiles": {"grow": 1.1}})", "dark.tiles.grow is not a key"},
        {R"("light": {}, "dark": {"palette": {"ink": "red"}})", "dark: palette.ink is not a"},
        {R"("palette": {"ink": "#000000"}, "light": {}, "dark": {"palette": {"ink": "#FFFFFF"}})",
         "dark.palette.ink is set for both sides"},
    };
    for (const auto& [sides, why] : cases) {
        const std::string found = refusal(R"({"format": 1, "name": "X", )" + sides + "}", {});
        expect(found.find(why) != std::string::npos, std::string{sides}
                                                         .append(" is refused for ")
                                                         .append(why)
                                                         .append(", not ")
                                                         .append(found));
    }
}

/// The ids light and dark themes had of their own stand for their theme on that side.
void formerIdsNameASide(const fs::path& root) {
    using opensu::theme::ThemeChoice;
    const InterfaceThemes themes{fs::path{OPENSU_ASSETS_DIR} / "interface-themes", root / "mine"};
    const std::vector<std::pair<std::string, ThemeChoice>> cases{
        {"", {"", Side::Dark}},
        {"backlit-light", {"backlit", Side::Light}},
        {"glass", {"glass", Side::Light}},
        {"glass-dark", {"glass", Side::Dark}},
        {"channels-dark", {"channels", Side::Dark}},
        {"user/channels-dark", {"channels", Side::Dark}},
        {"marquee-dark", {"marquee", Side::Dark}},
        {"field", {"field", Side::Light}},
        {"user/papercut", {"user/papercut", Side::Dark}},
    };
    for (const auto& [id, choice] : cases) {
        expect(themes.choiceOf(id, {}) == choice, id + " stands for its theme and side");
    }
    expect(themes.choiceOf("glass-dark", Side::Light) == ThemeChoice{"glass", Side::Light} &&
               themes.choiceOf("glass", Side::Dark) == ThemeChoice{"glass", Side::Dark},
           "the switch wins over the side an id had");
    write(root / "mine" / "glass-dark" / "theme.json", R"({"format": 1, "name": "Mine"})");
    expect(themes.choiceOf("user/glass-dark", {}).id == "user/glass-dark",
           "a player's own theme of that name stays theirs");
}

void idsNameOnlyThemeFolders(const fs::path& root) {
    write(root / "shipped" / "backlit" / "theme.json", R"({"format": 1, "name": "Backlit"})");
    write(root / "shipped" / "calm" / "theme.json", R"({"format": 1, "name": "Calm"})");
    write(root / "user" / "own" / "theme.json", R"({"format": 1, "name": "Own"})");
    write(root / "user" / "bad" / "theme.json", R"({"format": 1, "name": "Bad", "x": 1})");
    const InterfaceThemes themes{root / "shipped", root / "user"};
    std::vector<std::string> ids;
    for (const std::shared_ptr<const InterfaceTheme>& theme : themes.list(Side::Light)) {
        ids.push_back(theme->id);
    }
    expect(ids == std::vector<std::string>{"backlit", "calm", "user/own"},
           "the default leads the shipped, then the player's, a broken one left out");
    std::string error;
    for (const char* id :
         {"user/../shipped/calm", "user/", "../user/own", "a/b", "..", "user/a/b"}) {
        error.clear();
        expect(themes.open(id, Side::Dark, error) == nullptr && !error.empty(),
               std::string{id} + " names no theme");
    }
    const std::shared_ptr<const InterfaceTheme> gone =
        themes.openOrDefault({"user/calm", Side::Dark});
    expect(gone->id == "calm" && gone->folder == root / "shipped" / "calm",
           "a player's theme that is gone is the shipped one of its name");
    write(root / "user" / "calm" / "theme.json", R"({"format": 1, "name": "My calm"})");
    expect(themes.openOrDefault({"user/calm", Side::Dark})->name == "My calm",
           "a player's theme that is there wins over the shipped one of its name");
    const std::shared_ptr<const InterfaceTheme> broken =
        themes.openOrDefault({"user/bad", Side::Dark});
    expect(broken != nullptr && broken->id == "backlit",
           "a broken choice falls back to the default");
    expect(themes.openOrDefault({"withdrawn", Side::Dark})->id == "backlit",
           "a shipped theme that is gone falls back to the default");
}

void soundFilesStayInTheFolder(const fs::path& root) {
    const fs::path folder = root / "sounding";
    write(folder / "sounds" / "navigation.ogg", "a cue");
    write(root / "outside.ogg", "not the theme's");
    fs::create_symlink(fs::path{".."} / ".." / "outside.ogg", folder / "sounds" / "open.ogg");
    fs::create_directories(folder / "sounds" / "close.ogg");
    write(folder / "sounds" / "launch.ogg", "");
    fs::resize_file(folder / "sounds" / "launch.ogg", opensu::theme::soundLimit + 1);
    std::string error;
    const std::optional<InterfaceTheme> theme =
        parseTheme(R"({"format": 1, "name": "Sounding", "sounds": {"folder": "sounds"}})", folder,
                   "t", Side::Light, error);
    expect(theme.has_value(), "a theme with a sounds folder parses: " + error);
    if (!theme) {
        return;
    }
    const InterfaceTheme& sounding = *theme;
    using opensu::theme::soundFile;
    expect(soundFile(sounding, "navigation.ogg", error).has_value() && error.empty(),
           "a cue in the folder is the theme's");
    expect(!soundFile(sounding, "exit.ogg", error) && error.empty(),
           "a cue the folder lacks is none, and no fault");
    expect(!soundFile(sounding, "open.ogg", error) && error == "leads out of the theme's folder",
           "a link out of the folder is refused");
    expect(!soundFile(sounding, "close.ogg", error) && error == "is not a file",
           "a folder in a cue's name is refused");
    expect(!soundFile(sounding, "launch.ogg", error) && error == "is larger than 4 MiB",
           "a cue past the limit is refused");
    InterfaceTheme none;
    expect(!soundFile(none, "navigation.ogg", error) && error.empty(),
           "a theme without a sounds folder has no cues of its own");

    const InterfaceThemes shipped{fs::path{OPENSU_ASSETS_DIR} / "interface-themes",
                                  root / "no-user-themes"};
    const std::shared_ptr<const InterfaceTheme> channels =
        shipped.open("channels", Side::Dark, error);
    expect(channels != nullptr && !channels->music.empty() &&
               soundFile(*channels, "navigation.ogg", error).has_value(),
           "Channels brings its own cues and its music: " + error);
    for (const char* id : {"glass", "channels", "backlit"}) {
        const std::shared_ptr<const InterfaceTheme> theme = shipped.open(id, Side::Dark, error);
        expect(theme != nullptr && theme->gameColours != GameColourUse::None,
               std::string{id} + " takes the colours of the focused game");
    }
}

} // namespace

void oneFolderListsEachThemeOnce(const fs::path& root) {
    write(root / "backlit" / "theme.json", R"({"format": 1, "name": "Backlit"})");
    write(root / "calm" / "theme.json", R"({"format": 1, "name": "Calm"})");
    const InterfaceThemes themes{root, root};
    std::vector<std::string> ids;
    for (const std::shared_ptr<const InterfaceTheme>& theme : themes.list(Side::Light)) {
        ids.push_back(theme->id);
    }
    write(root / ".calm" / "theme.json", R"({"format": 1, "name": "Calm, half here"})");
    expect(themes.list(Side::Light).size() == 2, "a hidden folder is no theme");
    expect(themes.userId("calm") == "calm" &&
               InterfaceThemes{root, root / "own"}.userId("calm") == "user/calm",
           "a theme of the player's folder has the id it is listed by");
    expect(ids == std::vector<std::string>{"backlit", "calm"},
           "an install whose assets are the data directory lists each theme once");
}

int main() try {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "interface-theme";
    fs::remove_all(root);
    shippedThemesOpen();
    luminanceIsLinear();
    shippedThemesReadWell();
    aThemeHasTwoSides();
    formerIdsNameASide(root / "former");
    aThemeThatDoesNotReadIsFound(root / "check");
    anOlderThemeKeepsItsLook();
    aThemeStatesWhatItChanges(root / "small");
    brokenManifestsAreRefused(root / "broken");
    idsNameOnlyThemeFolders(root / "ids");
    soundFilesStayInTheFolder(root / "sounds");
    oneFolderListsEachThemeOnce(root / "one");
    fs::remove_all(root);
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
